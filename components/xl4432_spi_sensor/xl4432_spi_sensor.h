#pragma once

#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/spi/spi.h"

#include "xl4432.h"

namespace esphome {
namespace xl4432_spi_sensor {

class Xl4432SPISensor : public sensor::Sensor,
                        public Component,
                        public spi::SPIDevice<spi::BIT_ORDER_MSB_FIRST, spi::CLOCK_POLARITY_LOW,
                                              spi::CLOCK_PHASE_LEADING, spi::DATA_RATE_1MHZ>,
                        public Xl4432Bus {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  void set_irq_pin(GPIOPin *pin) { irq_pin_ = pin; }
  void set_meter_id(uint32_t id);
  void set_packet_sniff(bool v) { radio_.packetSniff = v; }
  void set_id_as_sync(bool v) { radio_.useIdAsSync = v; }
  void set_flowing_sensor(binary_sensor::BinarySensor *s) { flowing_sensor_ = s; }
  void set_leak_sensor(binary_sensor::BinarySensor *s) { leak_sensor_ = s; }
  void set_battery_low_sensor(binary_sensor::BinarySensor *s) { battery_low_sensor_ = s; }

  // Xl4432Bus
  uint8_t read_reg(uint8_t addr) override;
  void write_reg(uint8_t addr, uint8_t data) override;

 protected:
  void handle_packet_();

  GPIOPin *irq_pin_{nullptr};
  Xl4432 radio_{this};
  bool radio_ok_{false};
  uint32_t last_rx_check_{0};
  float last_published_{-1};
  uint32_t meter_serial_{0};
  binary_sensor::BinarySensor *flowing_sensor_{nullptr};
  binary_sensor::BinarySensor *leak_sensor_{nullptr};
  binary_sensor::BinarySensor *battery_low_sensor_{nullptr};

  // Packet statistics
  uint32_t stat_total_{0};
  uint32_t stat_valid_{0};
  uint32_t stat_corrected_[3]{0, 0, 0};  // 1-bit, 2-bit, 3-bit
  uint32_t stat_invalid_{0};
};

}  // namespace xl4432_spi_sensor
}  // namespace esphome
