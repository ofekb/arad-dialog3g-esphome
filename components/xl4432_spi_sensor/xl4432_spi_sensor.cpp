#include "xl4432_spi_sensor.h"

#include <cinttypes>

#include "esphome/core/log.h"

namespace esphome {
namespace xl4432_spi_sensor {

static const char *const TAG = "xl4432_spi_sensor";

// Si4432 identification registers
static const uint8_t REG_DEVICE_TYPE = 0x00;     // reads 0x08
static const uint8_t REG_DEVICE_VERSION = 0x01;  // reads 0x06 on rev B1

static const uint32_t RX_CHECK_INTERVAL_MS = 15000;

void Xl4432SPISensor::set_meter_id(uint32_t id) {
  // The meter transmits its serial number little-endian (LSB first) in packet
  // bytes 5-7: serial 14664566 = 0xDFC376 is sent as 76 C3 DF. Store it in
  // transmit order so it can be compared (and used as sync word) byte for byte.
  radio_.meter_id[0] = id & 0xFF;
  radio_.meter_id[1] = (id >> 8) & 0xFF;
  radio_.meter_id[2] = (id >> 16) & 0xFF;
  meter_serial_ = id;
}

uint8_t Xl4432SPISensor::read_reg(uint8_t addr) {
  this->enable();
  this->write_byte(addr & 0x7F);
  uint8_t data = this->read_byte();
  this->disable();
  return data;
}

void Xl4432SPISensor::write_reg(uint8_t addr, uint8_t data) {
  this->enable();
  this->write_byte(addr | 0x80);
  this->write_byte(data);
  this->disable();
}

void Xl4432SPISensor::setup() {
  this->spi_setup();
  this->irq_pin_->setup();

  uint8_t type = this->read_reg(REG_DEVICE_TYPE);
  uint8_t version = this->read_reg(REG_DEVICE_VERSION);
  if (type != 0x08) {
    ESP_LOGE(TAG, "Si4432 not found (device type 0x%02X, version 0x%02X) - check SPI wiring, 3.3V and SDN->GND",
             type, version);
    this->mark_failed();
    return;
  }
  ESP_LOGI(TAG, "Si4432 found (type 0x%02X, version 0x%02X)", type, version);

  radio_.resetRadio();
  radio_.initXl4432Registers();
  radio_ok_ = true;
  last_rx_check_ = millis();
}

void Xl4432SPISensor::loop() {
  if (!radio_ok_)
    return;

  // nIRQ is active low: the radio pulls it down when a packet is in the FIFO.
  if (!this->irq_pin_->digital_read()) {
    radio_.spiDisableReciver();
    radio_.checkForNewPacket();
    radio_.spiEnableReciver();
  }

  if (radio_.packetReady) {
    radio_.packetReady = false;
    this->handle_packet_();
  }

  // Make sure the receiver did not silently drop out of RX mode.
  uint32_t now = millis();
  if (now - last_rx_check_ > RX_CHECK_INTERVAL_MS) {
    last_rx_check_ = now;
    if (!radio_.receiverOn()) {
      ESP_LOGW(TAG, "Receiver was off - re-enabling RX");
      radio_.spiEnableReciver();
    }
  }
}

void Xl4432SPISensor::handle_packet_() {
  if (radio_.packetSniff) {
    ESP_LOGI("sniff", "%s", radio_.output);
    return;
  }

  PacketStatus status = radio_.validatePacket();
  stat_total_++;

  const char *tag = "??";
  bool publish = false;
  switch (status) {
    case PKT_VALID:
      tag = "OK";
      stat_valid_++;
      publish = true;
      break;

    case PKT_CORRECTED_1:
    case PKT_CORRECTED_2:
    case PKT_CORRECTED_3: {
      int nbits = status - PKT_CORRECTED_1 + 1;
      stat_corrected_[nbits - 1]++;
      radio_.meterMeasurment = radio_.extractMeterReading();
      radio_.binToHexString();  // output now shows the corrected packet
      tag = nbits == 1 ? "F1" : nbits == 2 ? "F2" : "F3";
      publish = true;
      break;
    }

    case PKT_INVALID:
      tag = "BAD";
      stat_invalid_++;
      break;

    case PKT_ID_MISMATCH:
      ESP_LOGD(TAG, "Other meter: %s", radio_.output);
      return;

    case PKT_VALID_TWO_PKT:
      tag = "2PK";
      stat_valid_++;
      publish = true;
      break;

    case PKT_NON_STANDARD:
      tag = "NS";
      break;

    default:
      break;
  }

  ESP_LOGI(TAG, "[%s] reading=%.3f pkt=%s", tag, radio_.meterMeasurment, radio_.output);

  if (publish) {
    const float reading = radio_.meterMeasurment;
    if (flowing_sensor_ != nullptr) {
      // Grew since the previous validated packet (~18-30 s ago) -> water is being drawn now
      flowing_sensor_->publish_state(last_published_ >= 0 && reading > last_published_);
    }
    if (!radio_.useIdAsSync) {
      // Byte 14: bit 3 = battery OK, bit 2 = no leak (both active-low)
      const uint8_t st = radio_.packet[14];
      if (leak_sensor_ != nullptr)
        leak_sensor_->publish_state((st & 0x04) == 0);
      if (battery_low_sensor_ != nullptr)
        battery_low_sensor_->publish_state((st & 0x08) == 0);
    }
    last_published_ = reading;
    this->publish_state(reading);
  }

  if (stat_total_ % 10 == 0) {
    uint32_t corrected = stat_corrected_[0] + stat_corrected_[1] + stat_corrected_[2];
    ESP_LOGI(TAG, "Pkts=%" PRIu32 " Valid=%" PRIu32 " Fix1=%" PRIu32 " Fix2=%" PRIu32 " Fix3=%" PRIu32
             " Bad=%" PRIu32 " (%.0f%% ok)",
             stat_total_, stat_valid_, stat_corrected_[0], stat_corrected_[1], stat_corrected_[2], stat_invalid_,
             100.0 * (stat_valid_ + corrected) / stat_total_);
  }
}

void Xl4432SPISensor::dump_config() {
  ESP_LOGCONFIG(TAG, "XL4432 / Si4432 Arad Dialog 3G receiver:");
  LOG_PIN("  IRQ Pin: ", this->irq_pin_);
  ESP_LOGCONFIG(TAG, "  Meter ID: 0x%06X (serial %u, on air %02X %02X %02X)", (unsigned) meter_serial_,
                (unsigned) meter_serial_, radio_.meter_id[0], radio_.meter_id[1], radio_.meter_id[2]);
  ESP_LOGCONFIG(TAG, "  Packet sniff: %s", YESNO(radio_.packetSniff));
  ESP_LOGCONFIG(TAG, "  ID as sync: %s", YESNO(radio_.useIdAsSync));
  LOG_SENSOR("  ", "Reading", this);
  LOG_BINARY_SENSOR("  ", "Flowing", this->flowing_sensor_);
  LOG_BINARY_SENSOR("  ", "Leak flag", this->leak_sensor_);
  LOG_BINARY_SENSOR("  ", "Battery low", this->battery_low_sensor_);
  if (this->is_failed()) {
    ESP_LOGE(TAG, "  Radio not found!");
  }
}

}  // namespace xl4432_spi_sensor
}  // namespace esphome
