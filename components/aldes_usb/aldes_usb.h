// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "protocol.h"
#include "esphome/components/time/real_time_clock.h"
#include "usb_transport.h"
#include "esphome/core/component.h"
#include "esphome/components/climate/climate.h"
#include "esphome/components/select/select.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/button/button.h"

namespace esphome::aldes_usb {
class AldesUSB;
class ObservedSensor : public sensor::Sensor {
 public:
  void invalidate();
};
class ObservedTextSensor : public text_sensor::TextSensor {
 public:
  void invalidate();
};
class ZoneClimate : public climate::Climate {
 public:
  ZoneClimate() { fan_mode.reset(); }
  void set_parent(AldesUSB *parent, uint8_t zone) { parent_ = parent; zone_ = zone; }
  void observed(const protocol::Report21 *report, float temperature);
 protected:
  climate::ClimateTraits traits() override;
  void control(const climate::ClimateCall &call) override;
  AldesUSB *parent_{nullptr};
  uint8_t zone_{0};
};
class ModeSelect : public select::Select {
 public:
  void set_parent(AldesUSB *parent, bool ecs) { parent_ = parent; ecs_ = ecs; }
  void invalidate();
  void observed(size_t index) { if (!has_state() || active_index_ != index) publish_state(index); }
 protected:
  void control(const std::string &value) override;
  AldesUSB *parent_{nullptr};
  bool ecs_{false};
};
class VacationClearButton : public button::Button {
 public:
  void set_parent(AldesUSB *parent) { parent_ = parent; }
 protected:
  void press_action() override;
  AldesUSB *parent_{nullptr};
};
class ReconnectUSBButton : public button::Button {
 public:
  void set_parent(AldesUSB *parent) { parent_ = parent; }
 protected:
  void press_action() override;
  AldesUSB *parent_{nullptr};
};

class ResetUSBButton : public button::Button {
 public:
  void set_parent(AldesUSB *parent) { parent_ = parent; }
 protected:
  void press_action() override;
  AldesUSB *parent_{nullptr};
};

class AldesUSB : public Component {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  void on_shutdown() override;
  float get_setup_priority() const override { return setup_priority::BUS; }
  void set_diagnostic_mode(bool value) { diagnostic_mode_ = value; }
  void set_allow_writes(bool value) { allow_writes_ = value; }
  void set_automatic_recovery(bool value) { automatic_recovery_ = value; }
  void set_raw_logging(bool value) { raw_logging_ = value; }
  void enable_zone(uint8_t i) { zones_[i].enabled = true; }
  void set_zone_climate(uint8_t i, ZoneClimate *ent) { zones_[i].climate = ent; }
  void set_zone_report_temperature(uint8_t i, ObservedSensor *ent) { zones_[i].report_temperature = ent; }
  void set_zone_temperature_sensor(uint8_t i, sensor::Sensor *ent) { zones_[i].temperature = ent; }
  void set_air_mode(ModeSelect *ent) { air_ = ent; }
  void set_ecs_mode(ModeSelect *ent) { ecs_ = ent; }
  void set_ecs_level(ObservedSensor *ent) { ecs_level_ = ent; }
  void set_time_source(time::RealTimeClock *source) { time_source_ = source; }
  void set_pac_clock(ObservedTextSensor *sensor) { pac_clock_ = sensor; }
  void set_vacation_departure(ObservedTextSensor *ent) { vacation_departure_ = ent; }
  void set_vacation_return(ObservedTextSensor *ent) { vacation_return_ = ent; }
  void set_diagnostic_sensor(uint8_t i, sensor::Sensor *ent) { diagnostic_sensors_[i] = ent; }
  void set_diagnostic_text(uint8_t i, text_sensor::TextSensor *ent) { diagnostic_text_[i] = ent; }
  void set_diagnostic_binary(uint8_t i, binary_sensor::BinarySensor *ent) { diagnostic_binary_[i] = ent; }
  void request_setpoint(uint8_t zone, float temperature);
  void request_mode(bool ecs, uint8_t mode);
  void request_vacation_clear();
  bool request_usb_reconnect();
  bool request_usb_reset();
 protected:
  void request_(const protocol::Command &command);
  void on_frame_(const protocol::Frame &frame);
  static void rejected_callback_(void *context, const uint8_t *data, size_t size, const char *reason);
  static void frame_callback_(void *context, const protocol::Frame &frame);
  void publish_(uint32_t now);
  void publish_timestamp_(ObservedTextSensor *sensor, uint32_t raw);
  void publish_diagnostics_(uint32_t now);
  bool load_budget_();
  bool save_budget_();
  void cancel_transport_(uint32_t now);
  void log_usb_traces_();
  void service_usb_reset_();
  struct Zone {
    bool enabled{false};
    ZoneClimate *climate{nullptr};
    ObservedSensor *report_temperature{nullptr};
    sensor::Sensor *temperature{nullptr};
  };
  std::array<Zone, 6> zones_{};
  std::array<sensor::Sensor *, 16> diagnostic_sensors_{};
  std::array<text_sensor::TextSensor *, 3> diagnostic_text_{};
  std::array<binary_sensor::BinarySensor *, 3> diagnostic_binary_{};
  ModeSelect *air_{nullptr}, *ecs_{nullptr};
  ObservedSensor *ecs_level_{nullptr};
  ObservedTextSensor *vacation_departure_{nullptr}, *vacation_return_{nullptr}, *pac_clock_{nullptr};
  time::RealTimeClock *time_source_{nullptr};
  protocol::Framer framer_{};
  protocol::Session session_{};
  bool diagnostic_mode_{true}, allow_writes_{false}, automatic_recovery_{false}, raw_logging_{false};
  bool published_available_{false}, persistence_ok_{false}, shutting_down_{false};
  uint32_t last_diagnostics_{0}, last_publish_{0}, seen_overflows_{0}, seen_errors_{0};
  uint32_t transport_generation_{0}, stopped_at_{0}, budget_window_{0};
  uint16_t saved_used_{0};
  uint8_t saved_attempts_{0}, usb_restarts_{0};
  bool restart_waiting_{false};
  enum class USBResetPhase : uint8_t { IDLE, STOP_QUEUED, OFF, FAILED };
  USBResetPhase usb_reset_phase_{USBResetPhase::IDLE};
  uint32_t usb_reset_stopped_at_{0};
  uint32_t frame_at_{0};
};
}  // namespace esphome::aldes_usb
