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
#include "esphome/components/switch/switch.h"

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
class RecoverySwitch : public switch_::Switch {
 public:
  void set_parent(AldesUSB *parent) { parent_ = parent; }
 protected:
  void write_state(bool state) override;
  AldesUSB *parent_{nullptr};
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

class DebugK1Button : public button::Button {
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

class ResetUSBButton : public button::Button {
 public:
  void set_parent(AldesUSB *parent) { parent_ = parent; }
 protected:
  void press_action() override;
  AldesUSB *parent_{nullptr};
};

class AcquisitionButton : public button::Button {
 public:
  void set_parent(AldesUSB *p) { parent_=p; }
  void set_action(uint8_t action) { action_=action; }
 protected:
  void press_action() override;
  AldesUSB *parent_{nullptr}; uint8_t action_{0};
};

class AldesUSB : public Component {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  void on_shutdown() override;
  bool begin_firmware_update();
  void end_firmware_update() { firmware_update_ = false; }
  float get_setup_priority() const override { return setup_priority::BUS; }
  void set_developer_mode(bool value) { developer_mode_ = value; }
  void set_allow_writes(bool value) { allow_writes_ = value; }
  void set_last_message(text_sensor::TextSensor *value) { last_message_ = value; }
  void user_message(const std::string &message);
  void zone_message(uint8_t zone, const char *message) { protocol::Command c{}; c.kind = protocol::CommandKind::SETPOINT; c.zone = zone; command_message_(c, message); }
  void set_automatic_recovery(bool value) { automatic_recovery_ = value; session_.set_options(persistence_ok_ && allow_writes_, persistence_ok_ && value); }
  void set_recovery_switch(RecoverySwitch *value) { recovery_switch_ = value; }
  void set_model_aqua(bool v) { model_aqua_ = v; }
  void set_secondary_polling(bool enabled, uint32_t technical, uint32_t configuration, bool temporary) {
    secondary_polling_=enabled; technical_interval_=technical; configuration_interval_=configuration; temporary_return_=temporary;
  }
  bool request_acquisition(uint8_t page);
  void set_monitoring_duration(uint32_t v) { monitoring_duration_=v; }
  void set_pac_identity(const std::string &v) { pac_identity_=v; }
  void set_fallback_limits(float a,float b,float c,float d) { fallback_limits_={{a,b,c,d}};fallback_limits_set_=true; }
  void set_effective_limit(uint8_t i,ObservedSensor *v) { effective_limit_sensors_[i]=v; }
  void set_limits_source(ObservedTextSensor *v) { limits_source_sensor_=v; }
  const std::array<float,4> &temperature_limits() const { return setpoint_limits_; }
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
  void request_debug_k1(bool increase);
  void request_mode(bool ecs, uint8_t mode);
  void request_vacation_clear();
  bool request_usb_reconnect();
  bool request_usb_reset();
  enum class AckOrigin : uint8_t { MANUAL, CONTROLLER };
  bool request_ack(uint8_t page, AckOrigin origin = AckOrigin::MANUAL);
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
  bool detailed_logging_() const { return developer_mode_ && raw_logging_; }
  void log_usb_traces_();
  void log_frame_(const char *label, const uint8_t *data, size_t size);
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
  std::array<sensor::Sensor *, 21> diagnostic_sensors_{};
  std::array<text_sensor::TextSensor *, 3> diagnostic_text_{};
  std::array<binary_sensor::BinarySensor *, 5> diagnostic_binary_{};
  ModeSelect *air_{nullptr}, *ecs_{nullptr};
  text_sensor::TextSensor *last_message_{nullptr};
  bool recovering_message_{false}, startup_message_{true}, connection_seen_{false};
  ObservedSensor *ecs_level_{nullptr};
  ObservedSensor *active_temperature_setback_{nullptr};
  ObservedTextSensor *valve_routing_{nullptr};
  ObservedTextSensor *vacation_departure_{nullptr}, *vacation_return_{nullptr}, *pac_clock_{nullptr};
  bool firmware_update_{false};
  time::RealTimeClock *time_source_{nullptr};
  protocol::Framer framer_{};
  protocol::Session session_{};
  RecoverySwitch *recovery_switch_{nullptr};
  bool developer_mode_{false}, allow_writes_{false}, automatic_recovery_{false}, raw_logging_{false};
  bool published_available_{false}, persistence_ok_{false}, shutting_down_{false};
  bool published_writable_{false};
  bool ages_published_{false};
  uint32_t last_age_publish_{0};
  uint32_t last_diagnostics_{0}, last_publish_{0}, seen_overflows_{0}, seen_errors_{0};
  uint32_t transport_generation_{0}, stopped_at_{0}, budget_window_{0};
  // Provenance for manual debug writes only; never used by acquisition.
  uint32_t debug_k1_generation_{0}, debug_mode_generation_{0};
  uint16_t saved_used_{0};
  uint8_t saved_attempts_{0}, usb_restarts_{0};
  bool restart_waiting_{false};
  enum class USBResetPhase : uint8_t { IDLE, STOP_QUEUED, OFF, FAILED };
  USBResetPhase usb_reset_phase_{USBResetPhase::IDLE};
  uint32_t usb_reset_stopped_at_{0}, manual_reset_at_{0};
  bool manual_reset_used_{false};
  bool manual_tx_pending_{false}, manual_hold_{false};
  uint32_t manual_tx_at_{0};
  bool ack_active_{false}, ack_delivered_{false}, ack_used_{false};
  uint8_t ack_page_{0}, ack_rx_page_{0};
  uint32_t ack_at_{0}, ack_last_{0}, last_valid_at_{0};
  bool model_aqua_{false};
  std::array<float,4> setpoint_limits_{{16,24,22,31}}, fallback_limits_{{16,24,22,31}};
  bool fallback_limits_set_{false};
  std::string pac_identity_{};
  const char *limits_source_{"builtin"};
  std::array<ObservedSensor *,4> effective_limit_sensors_{};
  ObservedTextSensor *limits_source_sensor_{nullptr};
  bool load_limits_();
  void invalidate_technical_();
  void observe_limits_(const std::array<float,4> &values);
  static bool valid_limits_(const std::array<float,4> &values);
  bool limits_seen_{false};
  std::array<ObservedSensor *, 27> secondary_sensors_{};
  std::array<ObservedTextSensor *, 4> secondary_texts_{};
  std::array<ObservedTextSensor *, 4> program_schedules_{};
  bool energy_attempted_{false};
  uint32_t energy_interval_{0}, energy_last_{0}, acquisition_started_{0};
  enum AcquisitionPhase : uint8_t {
    ACQ_IDLE, ENERGY_REQUESTED, ENERGY_RETURN, WAIT_STABLE,
    TECHNICAL=10, NUDGE_PENDING, RESTORE_PENDING, RECONCILE
  };
  AcquisitionPhase acquisition_phase_{ACQ_IDLE};
  uint8_t requested_page_{0}; bool requested_seen_{false}, stop_monitoring_{false};
  bool acquisition_response_seen_{false};
  uint32_t queued_generation_{0};
  uint32_t monitoring_duration_{600000};
  const char *return_failure_{"none"}; bool return_deferred_{false};
  bool suspension_message_{false};
  bool secondary_polling_{false}, temporary_return_{false}, acquisition_suspended_{false};
  uint32_t technical_interval_{900000}, configuration_interval_{21600000};
  std::array<uint32_t,5> report_seen_at_{};
  std::array<bool,5> report_seen_{};
  uint32_t technical_attempt_at_{0};
  bool technical_attempted_{false};
  uint32_t acquisition_finished_{0}, user_activity_at_{0}, technical24_at_{0};
  bool acquisition_finished_valid_{false}, technical24_seen_{false};
  uint8_t acquisition_controls_{0};
  struct ReturnJournal { uint32_t version{1}; uint16_t original{0}, temporary{0}; uint8_t phase{0}, mode{0}; } return_journal_{}, saved_return_{};
  bool saved_return_valid_{false};
  bool load_return_();
  bool save_return_();
  bool return_target_(uint16_t current, uint16_t &target, const char **reason = nullptr) const;
  void service_acquisition_(uint32_t now);
  void finish_acquisition_(uint32_t now, bool suspended=false);
  void cancel_retry_for_user_(uint32_t now);
  bool user_can_interrupt_acquisition_(uint32_t now) const;
  bool submit_return_(uint16_t value, bool restore, uint32_t now);
  bool last_valid_{false}, ping_valid_{false};
  uint32_t frame_at_{0};
};
}  // namespace esphome::aldes_usb
