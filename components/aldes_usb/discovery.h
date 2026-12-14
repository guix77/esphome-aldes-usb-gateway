// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <array>
#include "esphome/components/uart/uart.h"
#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"

namespace esphome::aldes_usb {
// A single transport consumer. Deliberately has no T.One session or NVS journal.
class DiscoveryUSB : public Component, public uart::UARTDevice {
 public:
  void set_link_available(bool value) { link_available_ = value; }
  void setup() override;
  void loop() override;
  void dump_config() override;
  void on_shutdown() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  void set_counter(uint8_t i, sensor::Sensor *s) { if (i < counters_.size()) counters_[i] = s; }
  void set_status(text_sensor::TextSensor *s) { status_ = s; }
  void set_mounted(binary_sensor::BinarySensor *s) { mounted_ = s; }
 protected:
  bool link_available_{true};
  void publish_();
  std::array<sensor::Sensor *, 1> counters_{};
  text_sensor::TextSensor *status_{nullptr};
  binary_sensor::BinarySensor *mounted_{nullptr};
  uint32_t sequence_{0}, last_publish_{0}, rx_bytes_{0};
  bool stopped_{false};
};
}
