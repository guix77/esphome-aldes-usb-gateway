// SPDX-License-Identifier: MIT
#pragma once
#include "esphome/core/defines.h"
#ifdef USE_ALDES_USB_TFLOW
#include "tflow_protocol.h"
#include <cmath>
#include "usb_transport.h"
#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/number/number.h"
#include "esphome/components/select/select.h"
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
class TFlowUSB;
class TFlowNumber : public number::Number {
 public:
  void set_parent(TFlowUSB *parent) { parent_ = parent; }
  // 0: observed setpoint with optimistic command overlay; 1/2: local day drafts.
  void set_kind(uint8_t kind) { kind_ = kind; }
  void invalidate();
 protected:
  void control(float value) override;
  TFlowUSB *parent_{nullptr};
  uint8_t kind_{0};
};
class TFlowModeSelect : public select::Select {
 public:
  void set_parent(TFlowUSB *parent) { parent_ = parent; }
  void observed(size_t index) { if (!has_state() || active_index_ != index) publish_state(index); }
  void invalidate();
 protected:
  void control(const std::string &value) override;
  TFlowUSB *parent_{nullptr};
};
// One reader/controller; no T.One session, preferences, replay or journal.
class TFlowUSB : public Component {
 public:
  void set_model(tflow::Model model) { model_ = model; }
  void set_setpoint(TFlowNumber *s) { setpoint_ = s; }
  void set_comfort_days(TFlowNumber *s) { comfort_days_ = s; }
  void set_vacation_days(TFlowNumber *s) { vacation_days_ = s; }
  void set_mode(TFlowModeSelect *s) { mode_ = s; }
  void set_last_command(text_sensor::TextSensor *s) { last_command_ = s; }
  bool request_temperature(float temperature);
  bool request_mode(uint8_t mode);
  bool request_days(uint8_t kind, float days);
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
  enum class Pending : uint8_t { NONE, TEMPERATURE, MODE };
  bool request_(const tflow::Command &command, Pending kind, float value);
  void finish_command_(const char *result);
  void command_result_(const char *result);
  void sync_controls_();
  void check_command_();
  tflow::Model model_{tflow::Model::HYGRO_PLUS};
  TFlowNumber *setpoint_{nullptr}, *comfort_days_{nullptr}, *vacation_days_{nullptr};
  TFlowModeSelect *mode_{nullptr};
  text_sensor::TextSensor *last_command_{nullptr};
  Pending pending_{Pending::NONE};
  float requested_{0}, observed_temperature_{NAN};
  uint8_t observed_mode_{0}, comfort_duration_{1}, vacation_duration_{2};
  uint32_t submitted_at_{0}, delivered_at_{0}, delivered_sequence_{0}, staged_sequence_{0};
  bool delivered_{false};
  static void decoded_(void *context, const tflow::Report &report, uint32_t at);
  void check_transport_();
  void lose_rx_();
  void invalidate_();
  void publish_report_();
  void publish_diagnostics_();
  std::array<TFlowSensor *, size_t(tflow::Field::COUNT)> sensors_{};
  std::array<binary_sensor::BinarySensor *, size_t(tflow::Flag::COUNT)> flags_{};
  std::array<sensor::Sensor *, 9> counters_{};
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

#endif  // USE_ALDES_USB_TFLOW
