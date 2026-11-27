// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "protocol.h"
#include "esphome/components/time/real_time_clock.h"
#include "usb_transport.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"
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
  void init_memory();
  void remember(uint16_t value);
  uint16_t remembered() const { return remembered_; }
 protected:
  climate::ClimateTraits traits() override;
  void control(const climate::ClimateCall &call) override;
  AldesUSB *parent_{nullptr};
  uint8_t zone_{0};
  ESPPreferenceObject preference_{};
  uint16_t remembered_{0};
  uint16_t persisted_{0};
  bool preference_failure_reported_{false};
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

class RewriteSetpointButton : public button::Button {
 public:
  void set_parent(AldesUSB *p) { parent_=p; }
 protected:
  void press_action() override;
  AldesUSB *parent_{nullptr};
};
class ExperimentalK6Button : public button::Button {
 public:
  void set_parent(AldesUSB *p) { parent_ = p; }
  void set_restore(bool restore) { restore_ = restore; }
 protected:
  void press_action() override;
  AldesUSB *parent_{nullptr};
  bool restore_{false};
};
class ExperimentalK1Button : public button::Button {
 public:
  void set_parent(AldesUSB *p) { parent_ = p; }
  void set_increase(bool increase) { increase_ = increase; }
 protected:
  void press_action() override;
  AldesUSB *parent_{nullptr};
  bool increase_{false};
};

class PongButton : public button::Button {
 public:
  void set_parent(AldesUSB *p) { parent_ = p; }
 protected:
  void press_action() override;
  AldesUSB *parent_{nullptr};
};

class AckButton : public button::Button {
 public:
  void set_parent(AldesUSB *p) { parent_ = p; }
  void set_page(uint8_t p) { page_ = p; }
 protected:
  void press_action() override;
  AldesUSB *parent_{nullptr};
  uint8_t page_{0};
};

class Page23Button : public button::Button {
 public:
  void set_parent(AldesUSB *parent) { parent_ = parent; }
 protected:
  void press_action() override;
  AldesUSB *parent_{nullptr};
};

class Page22Button : public button::Button {
 public:
  void set_parent(AldesUSB *parent) { parent_ = parent; }
 protected:
  void press_action() override;
  AldesUSB *parent_{nullptr};
};

class NavigationTestButton : public button::Button {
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
  void set_developer_mode(bool value) { developer_mode_ = value; }
  void set_allow_writes(bool value) { allow_writes_ = value; }
  void set_last_message(text_sensor::TextSensor *value) { last_message_ = value; }
  void user_message(const std::string &message);
  void zone_message(uint8_t zone, const char *message) { protocol::Command c{}; c.kind = protocol::CommandKind::SETPOINT; c.zone = zone; command_message_(c, message); }
  void set_automatic_recovery(bool value) { automatic_recovery_ = value; }
  void set_model_aqua(bool v) { model_aqua_ = v; }
  void set_energy_poll_interval(uint32_t v) { energy_interval_ = v; }
  void set_secondary_sensor(uint8_t i, ObservedSensor *v) { secondary_sensors_[i]=v; }
  void set_secondary_text(uint8_t i, ObservedTextSensor *v) { secondary_texts_[i]=v; }
  void set_program_schedule(uint8_t i, ObservedTextSensor *v) { program_schedules_[i]=v; }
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
  void set_active_temperature_setback(ObservedSensor *sensor) { active_temperature_setback_ = sensor; }
  void set_valve_routing(ObservedTextSensor *sensor) { valve_routing_ = sensor; }
  void set_vacation_departure(ObservedTextSensor *ent) { vacation_departure_ = ent; }
  void set_vacation_return(ObservedTextSensor *ent) { vacation_return_ = ent; }
  void set_diagnostic_sensor(uint8_t i, sensor::Sensor *ent) { diagnostic_sensors_[i] = ent; }
  void set_diagnostic_text(uint8_t i, text_sensor::TextSensor *ent) { diagnostic_text_[i] = ent; }
  void set_diagnostic_binary(uint8_t i, binary_sensor::BinarySensor *ent) { diagnostic_binary_[i] = ent; }
  void request_setpoint(uint8_t zone, float temperature);
  void request_zone_mode(uint8_t zone, climate::ClimateMode mode);
  void request_rewrite24();
  void request_experimental_k6(bool restore);
  void request_experimental_k1(bool increase);
  void request_mode(bool ecs, uint8_t mode);
  void request_vacation_clear();
  bool request_usb_reconnect();
  bool request_usb_reset();
  bool request_navigation_test();
  bool request_ack(uint8_t page, bool periodic = false);
  bool request_page22();
  bool request_page23();
 protected:
  void request_(const protocol::Command &command);
  void command_message_(const protocol::Command &command, const char *message);
  void unavailable_message_(const protocol::Command &command);
  void update_transaction_message_(protocol::CommandStatus previous);
  void recovery_message_();
  bool writes_available_(uint32_t now) const;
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
  // Presentation only: never supplied to Session or command validation.
  struct ControlDisplay {
    std::array<uint16_t, 6> setpoints{};
    uint8_t air{0xFF}, ecs{0xFF};
    protocol::CommandKind kind{protocol::CommandKind::RECOVERY};
    uint8_t zone{0};
    uint16_t requested{0};
    bool active{false};
    void observe(const protocol::Report21 &report);
    void begin(const protocol::Command &command);
    bool affects_zone(size_t index) const;
    void apply(protocol::Report21 &display, bool available, bool pending) const;
  } control_display_{};
  struct Zone {
    bool enabled{false};
    ZoneClimate *climate{nullptr};
    ObservedSensor *report_temperature{nullptr};
    sensor::Sensor *temperature{nullptr};
  };
  std::array<Zone, 6> zones_{};
  std::array<sensor::Sensor *, 19> diagnostic_sensors_{};
  std::array<text_sensor::TextSensor *, 3> diagnostic_text_{};
  std::array<binary_sensor::BinarySensor *, 5> diagnostic_binary_{};
  ModeSelect *air_{nullptr}, *ecs_{nullptr};
  text_sensor::TextSensor *last_message_{nullptr};
  bool recovering_message_{false}, startup_message_{true}, connection_seen_{false};
  ObservedSensor *ecs_level_{nullptr};
  ObservedSensor *active_temperature_setback_{nullptr};
  ObservedTextSensor *valve_routing_{nullptr};
  ObservedTextSensor *vacation_departure_{nullptr}, *vacation_return_{nullptr}, *pac_clock_{nullptr};
  time::RealTimeClock *time_source_{nullptr};
  protocol::Framer framer_{};
  protocol::Session session_{};
  bool rewrite24_active_{false};
  bool developer_mode_{false}, allow_writes_{false}, automatic_recovery_{false}, raw_logging_{false};
  bool published_available_{false}, persistence_ok_{false}, shutting_down_{false};
  bool ages_published_{false};
  uint32_t last_age_publish_{0};
  uint32_t last_diagnostics_{0}, last_publish_{0}, seen_overflows_{0}, seen_errors_{0};
  uint32_t transport_generation_{0}, stopped_at_{0}, budget_window_{0};
  uint16_t saved_used_{0};
  uint8_t saved_attempts_{0}, usb_restarts_{0};
  bool restart_waiting_{false};
  enum class USBResetPhase : uint8_t { IDLE, STOP_QUEUED, OFF, FAILED };
  USBResetPhase usb_reset_phase_{USBResetPhase::IDLE};
  uint32_t usb_reset_stopped_at_{0}, manual_reset_at_{0};
  bool manual_reset_used_{false};
  enum class NavigationPhase : uint8_t { IDLE, TX21, HELLO, TX20, REPORTS, FAILED };
  NavigationPhase navigation_{NavigationPhase::IDLE};
  uint32_t navigation_at_{0};
  uint8_t navigation_reports_{0};
  void navigation_fail_(const char *reason);
  bool page22_valid_{false}, page22_attempted_{false}, manual_tx_pending_{false};
  bool page23_valid_{false}, page23_attempted_{false};
  bool page21_attempted_{false}, manual_hold_{false};
  uint32_t page23_at_{0};
  uint32_t page22_at_{0}, manual_tx_at_{0};
  bool ack_active_{false}, ack_delivered_{false}, ack_used_{false};
  uint8_t ack_page_{0}, ack_rx_page_{0};
  uint32_t ack_at_{0}, ack_last_{0}, last_valid_at_{0};
  bool model_aqua_{false};
  std::array<float,4> setpoint_limits_{};
  bool limits_seen_{false};
  uint32_t limits_at_{0};
  std::array<ObservedSensor *, 28> secondary_sensors_{};
  std::array<ObservedTextSensor *, 4> secondary_texts_{};
  std::array<ObservedTextSensor *, 4> program_schedules_{};
  std::array<uint32_t,28> secondary_at_{};
  std::array<bool,28> secondary_seen_{};
  uint32_t energy_interval_{0}, energy_last_{0}, energy_started_{0};
  uint8_t energy_phase_{0};
  bool last_valid_{false}, ping_valid_{false};
  uint32_t frame_at_{0};
};
}  // namespace esphome::aldes_usb
