#pragma once

#include <cstdint>

namespace esphome {
namespace xl4432_spi_sensor {

static const uint8_t XL_FIFO_FULL = 0x40;
static const uint8_t XL_VALID_PACKET = 0x02;
static const uint8_t XL_PACKET_SIZE = 0x15;  // 21 bytes

enum PacketStatus {
  PKT_VALID,
  PKT_VALID_TWO_PKT,
  PKT_CORRECTED_1,
  PKT_CORRECTED_2,
  PKT_CORRECTED_3,
  PKT_INVALID,
  PKT_ID_MISMATCH,
  PKT_NON_STANDARD,
  PKT_SNIFF,
};

/// Register access the radio driver needs; implemented by the ESPHome SPI device.
class Xl4432Bus {
 public:
  virtual ~Xl4432Bus() = default;
  virtual uint8_t read_reg(uint8_t addr) = 0;
  virtual void write_reg(uint8_t addr, uint8_t data) = 0;
};

/// Si4432 driver + Arad Dialog 3G packet validation (ported from assafms/Dialog3g-Decoder).
class Xl4432 {
 public:
  explicit Xl4432(Xl4432Bus *bus) : bus_(bus) {}

  uint8_t meter_id[3]{0x12, 0x34, 0x56};
  uint8_t packet[XL_PACKET_SIZE + 1]{};
  char output[(XL_PACKET_SIZE * 2) + 1]{};
  float meterMeasurment{-1};
  bool packetReady{false};
  bool useIdAsSync{false};
  bool packetSniff{false};

  void resetRadio();
  void initXl4432Registers();
  void spiDisableReciver();
  void spiEnableReciver();
  bool receiverOn();
  void checkForNewPacket();

  PacketStatus validatePacket();
  float extractMeterReading();
  void binToHexString();

 private:
  Xl4432Bus *bus_;
  uint64_t expectedScramble();
  void readPacketFromFifo();
  void spiXl4432Fifo();
  void spiReadPacketFromFifo(uint8_t length);
  uint8_t spiReadRegister(uint8_t addr) { return bus_->read_reg(addr); }
  void spiWriteRegister(uint8_t addr, uint8_t data) { bus_->write_reg(addr, data); }
};

}  // namespace xl4432_spi_sensor
}  // namespace esphome
