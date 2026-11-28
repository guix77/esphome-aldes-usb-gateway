// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <array>
#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"

namespace esphome::aldes_usb {
// A single transport consumer. Deliberately has no T.One session or NVS journal.
class DiscoveryUSB : public Component {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  void on_shutdown() override;
  float get_setup_priority() const override { return setup_priority::BUS; }
  void set_counter(uint8_t i, sensor::Sensor *s) { if (i < counters_.size()) counters_[i] = s; }
  void set_status(text_sensor::TextSensor *s) { status_ = s; }
  void set_mounted(binary_sensor::BinarySensor *s) { mounted_ = s; }
 protected:
  void publish_();
  std::array<sensor::Sensor *, 12> counters_{};
  text_sensor::TextSensor *status_{nullptr};
  binary_sensor::BinarySensor *mounted_{nullptr};
  uint32_t sequence_{0}, last_publish_{0}, dropped_{0}, trace_dropped_{0}, errors_{0};
  bool stopped_{false};
};
}
