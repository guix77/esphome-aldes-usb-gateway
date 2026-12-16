// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "esphome/core/defines.h"
#ifdef USE_ALDES_USB_APPLICATION_TX
#include "protocol.h"
#include "esphome/components/datetime/datetime_entity.h"
#include "esphome/components/time/real_time_clock.h"
#include "esphome/components/uart/uart.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"
#include "esphome/components/climate/climate.h"
#include "esphome/components/select/select.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/button/button.h"
#include "esphome/components/switch/switch.h"
#include <vector>

namespace esphome::aldes_usb {
class AldesUSB;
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
class ContinuousMonitoringSwitch : public switch_::Switch {
 public:
  void set_parent(AldesUSB *parent) { parent_ = parent; }
 protected:
  void write_state(bool state) override;
  AldesUSB *parent_{nullptr};
};
class VacationDateTime : public datetime::DateTimeEntity {
 public:
  VacationDateTime() {year_=month_=day_=hour_=minute_=second_=0;}
  void set_parent(AldesUSB *p) { parent_=p; }
  void observed(uint32_t raw);
  bool prepared(uint32_t &raw) const;
  void discard() { dirty_=false; }
 protected:
  void control(const datetime::DateTimeCall &call) override;
  AldesUSB *parent_{nullptr};
  bool dirty_{false};
};
class VacationProgramButton : public button::Button {
 public:
  void set_parent(AldesUSB *p) { parent_=p; }
 protected:
  void press_action() override;
  AldesUSB *parent_{nullptr};
};
class VacationClearButton : public button::Button {
 public:
  void set_parent(AldesUSB *parent) { parent_ = parent; }
 protected:
  void press_action() override;
  AldesUSB *parent_{nullptr};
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


class AcquisitionButton : public button::Button {
 public:
  void set_parent(AldesUSB *p) { parent_=p; }
  void set_action(uint8_t action) { action_=action; }
 protected:
  void press_action() override;
  AldesUSB *parent_{nullptr}; uint8_t action_{0};
};

class AldesUSB : public Component, public uart::UARTDevice {
 public:
  void set_link_available(bool value) { if (value != link_available_) { link_available_ = value; link_changed_ = true; link_epoch_++; } }
  void setup() override;
  void loop() override;
  void dump_config() override;
  void on_shutdown() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  void set_developer_mode(bool value) { developer_mode_ = value; }
  void set_last_message(text_sensor::TextSensor *value) { last_message_ = value; }
  void user_message(const std::string &message);
  void zone_message(uint8_t zone, const char *message) { protocol::Command c{}; c.kind = protocol::CommandKind::SETPOINT; c.zone = zone; command_message_(c, message); }
  void set_automatic_recovery(bool value) { automatic_recovery_ = value; session_.set_options(persistence_ok_, persistence_ok_ && value); }
  void set_recovery_switch(RecoverySwitch *value) { recovery_switch_ = value; }
  void set_model_aqua(bool v) { model_aqua_ = v; }
  bool request_acquisition(uint8_t page);
  void set_continuous_monitoring_switch(ContinuousMonitoringSwitch *value) { continuous_monitoring_switch_ = value; }
  void request_continuous_monitoring(bool enabled);
  void set_fallback_limits(float a,float b,float c,float d) { fallback_limits_={{a,b,c,d}};fallback_limits_set_=true; }
  void set_effective_limit(uint8_t i,sensor::Sensor *v) { effective_limit_sensors_[i]=v; }
  void set_limits_source(ObservedTextSensor *v) { limits_source_sensor_=v; }
  const std::array<float,4> &temperature_limits() const { return setpoint_limits_; }
  void set_energy_poll_interval(uint32_t v) { energy_interval_ = v; }
  void set_dhw_heating(binary_sensor::BinarySensor *v) { dhw_heating_=v; }
  void set_secondary_sensor(uint8_t i, sensor::Sensor *v) { secondary_sensors_[i]=v; }
  void set_raw_sensor(uint8_t i, uint8_t page, uint8_t offset, uint8_t width, sensor::Sensor *v) {
    raw_sensors_[i] = {v, page, offset, width};
  }
  void set_program_schedule(uint8_t i, ObservedTextSensor *v) { program_schedules_[i]=v; }
  void set_raw_logging(bool value) { raw_logging_ = value; }
  void enable_zone(uint8_t i) { zones_[i].enabled = true; }
  void set_zone_climate(uint8_t i, ZoneClimate *ent) { zones_[i].climate = ent; }
  void set_zone_report_temperature(uint8_t i, sensor::Sensor *ent) { zones_[i].report_temperature = ent; }
  void set_zone_temperature_sensor(uint8_t i, sensor::Sensor *ent) { zones_[i].temperature = ent; }
  void set_air_mode(ModeSelect *ent) { air_ = ent; }
  void set_ecs_mode(ModeSelect *ent) { ecs_ = ent; }
  void set_ecs_level(sensor::Sensor *ent) { ecs_level_ = ent; }
  void set_installation_id(text_sensor::TextSensor *ent) { installation_id_ = ent; }
  void set_time_source(time::RealTimeClock *source) { time_source_ = source; }
  void set_clock_out_of_sync(binary_sensor::BinarySensor *sensor) { clock_out_of_sync_ = sensor; }
  void set_pac_clock(ObservedTextSensor *sensor) { pac_clock_ = sensor; }
  void set_unknown_word(uint8_t index, sensor::Sensor *sensor) { unknown_words_[index] = sensor; }
  void set_heating_setback(sensor::Sensor *sensor) { heating_setback_ = sensor; }
  void set_household_composition(text_sensor::TextSensor *sensor) { household_composition_ = sensor; }
  void set_unknown_86(sensor::Sensor *sensor) { unknown_86_ = sensor; }
  void set_vacation_departure(ObservedTextSensor *ent) { vacation_departure_ = ent; }
  void set_vacation_departure_draft(VacationDateTime *ent) { vacation_departure_draft_ = ent; }
  void set_vacation_return(ObservedTextSensor *ent) { vacation_return_ = ent; }
  void set_vacation_return_draft(VacationDateTime *ent) { vacation_return_draft_ = ent; }
  void set_diagnostic_sensor(uint8_t i, sensor::Sensor *ent) { diagnostic_sensors_[i] = ent; }
  void set_diagnostic_text(uint8_t i, text_sensor::TextSensor *ent) { diagnostic_text_[i] = ent; }
  void set_diagnostic_binary(uint8_t i, binary_sensor::BinarySensor *ent) { diagnostic_binary_[i] = ent; }
  void request_setpoint(uint8_t zone, float temperature);
  void request_zone_mode(uint8_t zone, climate::ClimateMode mode);
  void request_zone_mode(uint8_t zone, climate::ClimateMode mode, float temperature);
  void request_mode(bool ecs, uint8_t mode);
  void request_vacation_clear();
  void request_vacation_program();
  bool vacation_editable() const;
  enum class AckOrigin : uint8_t { MANUAL, CONTROLLER };
  bool request_ack(uint8_t page, AckOrigin origin = AckOrigin::MANUAL);
 protected:
  bool link_available_{true}, link_changed_{false}, tx_pending_{false}, tx_halted_{false};
  uint32_t tx_requested_at_{0}, rx_bytes_{0}, link_epoch_{0};
  bool request_tx_(const uint8_t *data, size_t size);
  bool unread_() const { return parent_->available() != 0 || framer_.partial(); }
  void service_tx_(uint32_t now);
  // Nine volatile intentions: six zones, Air, DHW, and vacation. Frames are
  // constructed only for submission; no submitted setting is ever replayed.
  static constexpr uint32_t SETTING_WAIT_MS = 90000;
  struct PendingSetting {
    protocol::CommandKind kind{protocol::CommandKind::SETPOINT};
    bool active{false}, zone_mode{false};
    uint8_t zone{0};
    uint16_t value{0};
    uint16_t explicit_target{0}; // Nonzero only for a combined mode + target call.
    uint32_t departure{0}, return_date{0}, received_at{0}, order{0}, predecessor_id{0};
    protocol::Report21 baseline{};
  };
  std::array<PendingSetting, 9> pending_settings_{};
  uint32_t setting_order_{0}, active_setting_id_{0};
  static size_t setting_slot_(protocol::CommandKind kind, uint8_t zone);
  bool has_pending_settings_() const;
  bool settings_wait_allowed_(uint32_t now) const;
  void cancel_pending_settings_(const char *reason, int slot = -1);
  void observe_pending_settings_();
  const char *build_setting_(const PendingSetting &setting, protocol::Command &command, bool planned = false) const;
  void enqueue_setting_(PendingSetting setting);
  void service_pending_settings_(uint32_t now);
  bool submit_setting_(const PendingSetting &setting);
  void command_message_(const protocol::Command &command, const char *message);
  void unavailable_message_(const protocol::Command &command);
  void update_transaction_message_(protocol::CommandStatus previous);
  void recovery_message_();
  bool writes_available_(uint32_t now) const;
  bool k1_recovery_allowed_() const;
  void on_frame_(const protocol::Frame &frame);
  // Presentation only; protocol state is updated synchronously during RX.
  struct FramePresentation {
    protocol::Frame frame;
    uint32_t at, reports;
    const char *rejection{nullptr};
    uint8_t ack_page{0}, recovery_page{0};
    uint32_t ack_at{0};
    bool suppress_technical{false};
    bool settings_confirmed{false};
  };
  std::vector<FramePresentation> frame_presentations_;
  bool defer_presentation_{false}, limits_pending_{false}, vacation_presentation_pending_{false};
  std::string deferred_message_;
  const char *deferred_recovery_reason_{nullptr};
  void queue_frame_presentation_(FramePresentation event);
  void present_frames_();
  void present_frame_(const FramePresentation &event);
  void finish_presentation_();
  void persist_limits_();
  static void rejected_callback_(void *context, const uint8_t *data, size_t size, const char *reason);
  static void frame_callback_(void *context, const protocol::Frame &frame);
  void publish_(uint32_t now);
  void observe_clock_(uint32_t raw, uint32_t at);
  void publish_timestamp_(ObservedTextSensor *sensor, uint32_t raw);
  void publish_diagnostics_(uint32_t now);
  const char *recovery_status_(uint32_t now) const;
  void service_recovery_(uint32_t now);
  void publish_recovery_diagnostic_(const char *reason);
  void interrupt_recovery_diagnostic_();
  void cancel_transport_(uint32_t now);
  bool detailed_logging_() const { return developer_mode_ && raw_logging_; }
  void log_frame_(const char *label, const uint8_t *data, size_t size);
  // Presentation only: never supplied to Session or command validation.
  struct ControlDisplay {
    std::array<uint16_t, 6> setpoints{};
    uint8_t air{0xFF}, ecs{0xFF};
    protocol::CommandKind kind{protocol::CommandKind::RECOVERY};
    uint8_t zone{0};
    uint16_t requested{0};
    bool active{false};
    // Fields needing one publication after a waiting intention changes/removes.
    uint8_t refresh{0};
    uint32_t publication{0}; // Stop an older projection after a nested publication.
    void observe(const protocol::Report21 &report);
    void begin(const protocol::Command &command);
    void apply(protocol::Report21 &display, bool pending) const;
  } control_display_{};
  struct Zone {
    bool enabled{false};
    ZoneClimate *climate{nullptr};
    sensor::Sensor *report_temperature{nullptr};
    sensor::Sensor *temperature{nullptr};
  };
  std::array<Zone, 6> zones_{};
  std::array<sensor::Sensor *, 4> diagnostic_sensors_{};
  std::array<text_sensor::TextSensor *, 4> diagnostic_text_{};
  std::array<binary_sensor::BinarySensor *, 3> diagnostic_binary_{};
  ModeSelect *air_{nullptr}, *ecs_{nullptr};
  text_sensor::TextSensor *last_message_{nullptr};
  text_sensor::TextSensor *installation_id_{nullptr};
  bool recovering_message_{false}, startup_message_{true}, connection_seen_{false};
  bool recovery_announced_{false}, recovery_paused_message_{false};
  sensor::Sensor *ecs_level_{nullptr};
  std::array<sensor::Sensor *, 8> unknown_words_{};
  sensor::Sensor *heating_setback_{nullptr};
  text_sensor::TextSensor *household_composition_{nullptr};
  sensor::Sensor *unknown_86_{nullptr};
  VacationDateTime *vacation_departure_draft_{nullptr}, *vacation_return_draft_{nullptr};
  ObservedTextSensor *vacation_departure_{nullptr}, *vacation_return_{nullptr};
  ObservedTextSensor *pac_clock_{nullptr};
  binary_sensor::BinarySensor *clock_out_of_sync_{nullptr};
  time::RealTimeClock *time_source_{nullptr};
  protocol::Framer framer_{};
  protocol::Session session_{};
  RecoverySwitch *recovery_switch_{nullptr};
  ContinuousMonitoringSwitch *continuous_monitoring_switch_{nullptr};
  bool continuous_monitoring_{false};
  void stop_continuous_monitoring_();
  bool request_acquisition_(uint8_t page,bool immediate);
  bool developer_mode_{false}, automatic_recovery_{false}, raw_logging_{false};
  bool published_available_{false}, persistence_ok_{false}, shutting_down_{false};
  bool published_writable_{false};
  bool ages_published_{false};
  uint32_t last_age_publish_{0};
  uint32_t last_diagnostics_{0}, last_publish_{0};
  const char *recovery_wait_reason_{"idle"};
  uint8_t recovery_observed_page_{0};
  bool recovery_observation_pending_{false};
  uint32_t recovery_drained_at_{0};
  uint8_t recovery_diagnostic_page_{0}, recovery_next_report_{0};
  const char *recovery_delivery_{"none"};
  bool recovery_observation_interrupted_{false};
  bool manual_tx_pending_{false};
  // Deliberate developer ownership: never timed out by automatic recovery.
  bool manual_hold_{false};
  uint32_t manual_tx_at_{0};
  bool ack_active_{false}, ack_drained_{false}, ack_used_{false};
  uint8_t ack_page_{0}, ack_rx_page_{0};
  uint32_t ack_at_{0}, ack_drained_at_{0}, ack_last_{0}, last_valid_at_{0};
  bool model_aqua_{false};
  std::array<float,4> setpoint_limits_{{16,24,22,31}}, fallback_limits_{{16,24,22,31}};
  bool fallback_limits_set_{false};
  const char *limits_source_{"builtin"};
  std::array<sensor::Sensor *,4> effective_limit_sensors_{};
  ObservedTextSensor *limits_source_sensor_{nullptr};
  std::array<float,4> saved_limits_{};
  bool saved_limits_valid_{false};
  bool load_limits_();
  void observe_limits_(const std::array<float,4> &values);
  static bool valid_limits_(const std::array<float,4> &values);
  bool limits_seen_{false};
  binary_sensor::BinarySensor *dhw_heating_{nullptr};
  bool dhw_heating_valid_{false};
  uint32_t dhw_heating_at_{0};
  std::array<sensor::Sensor *, 85> secondary_sensors_{};
  struct RawSensor {
    sensor::Sensor *sensor{nullptr};
    uint8_t page{0}, offset{0}, width{0};
  };
  std::array<RawSensor, 33> raw_sensors_{};
  void observe_raw_sensors_(const protocol::Frame &frame);
  std::array<ObservedTextSensor *, 4> program_schedules_{};
  bool energy_attempted_{false};
  uint32_t energy_interval_{0}, energy_last_{0}, acquisition_started_{0};
  enum AcquisitionPhase : uint8_t {
    ACQ_IDLE, ENERGY_REQUESTED, ENERGY_RETURN, WAIT_STABLE,
    TECHNICAL=10, MONITORING, NUDGE_PENDING, RESTORE_PENDING, RECONCILE
  };
  AcquisitionPhase acquisition_phase_{ACQ_IDLE};
  uint8_t requested_page_{0}; bool requested_seen_{false}, stop_monitoring_{false};
  bool acquisition_response_seen_{false};
  bool return_wait_report_{false};
  uint32_t queued_link_epoch_{0};
  const char *return_failure_{"none"}; bool return_deferred_{false};
  bool suspension_message_{false};
  bool acquisition_suspended_{false};
  uint32_t return_stable_since_{0};
  bool return_stable_valid_{false};
  uint32_t return_watch_started_{0};
  uint16_t return_watch_temporary_{0};
  bool return_watch_active_{false};
  std::array<uint32_t,5> report_seen_at_{};
  std::array<bool,5> report_seen_{};
  uint32_t acquisition_finished_{0}, technical24_at_{0};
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

#endif  // USE_ALDES_USB_APPLICATION_TX
