// SPDX-License-Identifier: MIT
#pragma once
#include "tflow_protocol.h"
#include "usb_transport.h"
#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"

namespace esphome::aldes_usb {
class TFlowSensor : public sensor::Sensor {
 public:
  void invalidate();
};
class TFlowTextSensor : public text_sensor::TextSensor {
 public:
  void invalidate();
};
// One passive consumer; no T.One session, commands, preferences or journal.
class TFlowUSB : public Component {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  void on_shutdown() override;
  float get_setup_priority() const override { return setup_priority::BUS; }
  void set_sensor(uint8_t i, TFlowSensor *s) { if (i < sensors_.size()) sensors_[i] = s; }
  void set_flag(uint8_t i, binary_sensor::BinarySensor *s) { if (i < flags_.size()) flags_[i] = s; }
  void set_software(TFlowTextSensor *s) { software_ = s; }
  void set_counter(uint8_t i, sensor::Sensor *s) { if (i < counters_.size()) counters_[i] = s; }
  void set_status(text_sensor::TextSensor *s) { status_ = s; }
  void set_capture_status(text_sensor::TextSensor *s) { capture_status_ = s; }
  void set_mounted(binary_sensor::BinarySensor *s) { mounted_ = s; }
  void set_available(binary_sensor::BinarySensor *s) { available_ = s; }
 protected:
  static void decoded_(void *context, const tflow::Report &report, uint32_t at);
  void check_transport_();
  void lose_rx_();
  void invalidate_();
  void publish_report_();
  void publish_diagnostics_();
  std::array<TFlowSensor *, size_t(tflow::Field::COUNT)> sensors_{};
  std::array<binary_sensor::BinarySensor *, size_t(tflow::Flag::COUNT)> flags_{};
  std::array<sensor::Sensor *, 16> counters_{};
  TFlowTextSensor *software_{nullptr};
  text_sensor::TextSensor *status_{nullptr}, *capture_status_{nullptr};
  binary_sensor::BinarySensor *mounted_{nullptr}, *available_{nullptr};
  tflow::Framer framer_;
  tflow::Report staged_report_;
  usb::Stats health_{};
  uint32_t generation_{0}, continuity_{0}, capture_sequence_{0};
  uint32_t staged_at_{0}, last_report_at_{0}, last_publish_{0};
  bool continuity_seen_{false}, quarantine_{false}, staged_{false};
  bool report_seen_{false}, valid_{false}, rx_fault_{false}, stopped_{false};
};
}  // namespace esphome::aldes_usb
