// SPDX-License-Identifier: MIT
#pragma once
#include "esphome/core/defines.h"
#ifdef USE_ALDES_USB_TFLOW
#include "tflow_protocol.h"
#include <cmath>
#include "esphome/components/uart/uart.h"
#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/number/number.h"
#include "esphome/components/select/select.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"

namespace esphome::aldes_usb {
class TFlowUSB;
class TFlowNumber : public number::Number {
 public:
  void set_parent(TFlowUSB *parent) { parent_ = parent; }
  // 0: observed setpoint with optimistic command overlay; 1/2: local day drafts.
  void set_kind(uint8_t kind) { kind_ = kind; }
 protected:
  void control(float value) override;
  TFlowUSB *parent_{nullptr};
  uint8_t kind_{0};
};
class TFlowModeSelect : public select::Select {
 public:
  void set_parent(TFlowUSB *parent) { parent_ = parent; }
  void observed(size_t index) { if (!has_state() || active_index_ != index) publish_state(index); }
 protected:
  void control(const std::string &value) override;
  TFlowUSB *parent_{nullptr};
};
// One reader/controller; no T.One session, preferences, replay or journal.
class TFlowUSB : public Component, public uart::UARTDevice {
 public:
  void set_link_available(bool value) { link_available_ = value; }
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
  float get_setup_priority() const override { return setup_priority::DATA; }
  void set_sensor(uint8_t i, sensor::Sensor *s) { if (i < sensors_.size()) sensors_[i] = s; }
  void set_flag(uint8_t i, binary_sensor::BinarySensor *s) { if (i < flags_.size()) flags_[i] = s; }
  void set_software(text_sensor::TextSensor *s) { software_ = s; }
  void set_counter(uint8_t i, sensor::Sensor *s) { if (i < counters_.size()) counters_[i] = s; }
  void set_status(text_sensor::TextSensor *s) { status_ = s; }
  void set_capture_status(text_sensor::TextSensor *s) { capture_status_ = s; }
  void set_mounted(binary_sensor::BinarySensor *s) { mounted_ = s; }
  void set_available(binary_sensor::BinarySensor *s) { available_ = s; }
 protected:
  bool link_available_{true};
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
  uint32_t submitted_at_{0}, drained_at_{0}, submitted_sequence_{0}, staged_sequence_{0};
  bool drained_{false};
  static void decoded_(void *context, const tflow::Report &report, uint32_t at);
  void check_transport_();
  void invalidate_();
  void publish_report_();
  void publish_diagnostics_();
  std::array<sensor::Sensor *, size_t(tflow::Field::COUNT)> sensors_{};
  std::array<binary_sensor::BinarySensor *, size_t(tflow::Flag::COUNT)> flags_{};
  std::array<sensor::Sensor *, 5> counters_{};
  text_sensor::TextSensor *software_{nullptr};
  text_sensor::TextSensor *status_{nullptr}, *capture_status_{nullptr};
  binary_sensor::BinarySensor *mounted_{nullptr}, *available_{nullptr};
  tflow::Framer framer_;
  tflow::Report staged_report_;
  uint32_t report_sequence_{0}, capture_sequence_{0}, rx_bytes_{0};
  bool tx_pending_{false};
  uint32_t staged_at_{0}, last_report_at_{0}, last_publish_{0};
  bool staged_{false}, link_was_available_{true};
  bool report_seen_{false}, valid_{false}, rx_fault_{false}, stopped_{false};
};
}  // namespace esphome::aldes_usb

#endif  // USE_ALDES_USB_TFLOW
