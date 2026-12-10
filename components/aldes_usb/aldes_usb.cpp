// SPDX-License-Identifier: Apache-2.0
#include "esphome/core/defines.h"
#ifdef USE_ALDES_USB_APPLICATION_TX
#include "aldes_usb.h"
#include "vacation_time.h"
#include <ctime>
#include "secondary.h"
#include "usb_diagnostics.h"
#include "schedule_format.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#ifdef USE_CONTROLLER_REGISTRY
#include "esphome/core/controller_registry.h"
#endif
#include "nvs.h"
#include "esp_timer.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace esphome::aldes_usb {
static const char *const TAG = "aldes_usb";
using namespace protocol;
// Match RX event timestamps exactly; ESPHome millis() may use RTOS ticks.
static uint32_t now_ms() { return uint32_t(esp_timer_get_time() / 1000); }

static bool same_float(float a, float b) { return a == b || (std::isnan(a) && std::isnan(b)); }
void AldesUSB::user_message(const std::string &message) {
  startup_message_ = false;
  if (last_message_ != nullptr && (!last_message_->has_state() || last_message_->state != message))
    last_message_->publish_state(message);
}
void AldesUSB::command_message_(const Command &command, const char *message) {
  char label[32];
  if (command.kind == CommandKind::SETPOINT) std::snprintf(label,sizeof(label),"Thermostat K%u",unsigned(command.zone+1));
  else if (command.kind == CommandKind::AIR) std::snprintf(label,sizeof(label),"Air mode");
  else if (command.kind == CommandKind::ECS) std::snprintf(label,sizeof(label),"Hot water mode");
  else if (command.kind == CommandKind::VACATION_CLEAR || command.kind == CommandKind::VACATION_SET) std::snprintf(label,sizeof(label),"Vacation");
  else std::snprintf(label,sizeof(label),"Request");
  recovering_message_ = false; recovery_paused_message_ = false;
  user_message(std::string(label) + ": " + message);
}
void AldesUSB::unavailable_message_(const Command &command) {
  if (session_.pending() || ack_active_ || manual_tx_pending_ || acquisition_phase_)
    command_message_(command, "Not sent. Another operation is in progress; try again.");
  else if (!persistence_ok_) command_message_(command, "Not sent. Storage error; check the gateway.");
  else if (!usb::mounted() || restart_waiting_) command_message_(command, "Not sent. Check the connection and try again.");
  else command_message_(command, "Not sent. Waiting for current system data; try again.");
}
void AldesUSB::update_transaction_message_(CommandStatus previous) {
  if (session_.status == previous || session_.command().kind == CommandKind::RECOVERY) return;
  if (session_.status == CommandStatus::UNCONFIRMED || session_.status == CommandStatus::DELIVERY_UNKNOWN)
    cancel_pending_settings_("Cancelled. Previous delivery or application is uncertain; check settings.");
  if(!session_.pending() && (session_.command().kind==CommandKind::VACATION_SET || session_.command().kind==CommandKind::VACATION_CLEAR)) {
    if(vacation_departure_draft_) {vacation_departure_draft_->discard();vacation_departure_draft_->observed(session_.report.departure);}
    if(vacation_return_draft_) {vacation_return_draft_->discard();vacation_return_draft_->observed(session_.report.return_date);}
  }
  if(session_.status==CommandStatus::CONFIRMED && session_.command().kind==CommandKind::VACATION_SET) {
    const auto &b=session_.command().baseline;
    if(b.setpoints!=session_.report.setpoints || b.air!=session_.report.air || b.ecs!=session_.report.ecs)
      ESP_LOGW(TAG,"Vacation dates confirmed; other settings differ from submission snapshot; check PAC and external changes");
  }
  if (session_.status == CommandStatus::CONFIRMED) command_message_(session_.command(), "Change confirmed.");
  else if (session_.status == CommandStatus::UNCONFIRMED) command_message_(session_.command(), "Sent but not confirmed. Check settings before retrying.");
  else if (session_.status == CommandStatus::DELIVERY_UNKNOWN) command_message_(session_.command(), "Delivery uncertain. Check settings before retrying.");
}
void AldesUSB::recovery_message_() {
  if (!recovering_message_) return;
  char message[96];
  if (session_.recovery_stabilizing())
    std::snprintf(message,sizeof(message),"Connection recovering: %u of 3 checks complete.",unsigned(session_.good_reports()));
  else { std::snprintf(message,sizeof(message),session_.pending()?"Connection restored. Waiting for confirmation.":"Connection restored. Ready to try again."); recovering_message_ = false; }
  user_message(message);
}
void AldesUSB::ControlDisplay::observe(const Report21 &report) {
  for (size_t i = 0; i < setpoints.size(); i++)
    if (report.setpoints[i] <= 3500) setpoints[i] = report.setpoints[i];
  if (report.air <= 8) air = report.air;
  if (report.ecs <= 2) ecs = report.ecs;
}
void AldesUSB::ControlDisplay::begin(const Command &command) {
  kind = command.kind; zone = command.zone; requested = command.value;
  active = kind == CommandKind::SETPOINT || kind == CommandKind::AIR || kind == CommandKind::ECS;
}
void AldesUSB::ControlDisplay::apply(Report21 &display, bool available, bool pending) const {
  if (!available) {
    display.setpoints = setpoints; display.air = air; display.ecs = ecs;
  }
  // A target remains visible even when the current report's air mode is invalid.
  if (display.air > 8) display.air = air;
  switch (kind) {
    case CommandKind::SETPOINT: display.setpoints[zone] = pending ? requested : setpoints[zone]; break;
    case CommandKind::AIR: display.air = pending ? uint8_t(requested) : air; break;
    case CommandKind::ECS: display.ecs = pending ? uint8_t(requested) : ecs; break;
    default: break;
  }
}
template<typename T, typename V> static void publish_changed(T *entity, const V &value) {
  if (entity == nullptr) return;
  if (!entity->has_state() || entity->state != value) entity->publish_state(value);
}
template<typename T> static void publish_changed(T *entity, float value) {
  if (entity != nullptr && (!entity->has_state() || !same_float(entity->state, value))) entity->publish_state(value);
}
void ObservedSensor::invalidate() {
  if (!has_state()) return;
  state = NAN; set_has_state(false);
  callback_.call(NAN);
#if defined(USE_CONTROLLER_REGISTRY) && defined(USE_SENSOR)
  ControllerRegistry::notify_sensor_update(this);
#endif
}
void ObservedTextSensor::invalidate() {
  if (!has_state()) return;
  state.clear(); set_has_state(false);
  callback_.call(state);
#if defined(USE_CONTROLLER_REGISTRY) && defined(USE_TEXT_SENSOR)
  ControllerRegistry::notify_text_sensor_update(this);
#endif
}

climate::ClimateTraits ZoneClimate::traits() {
  climate::ClimateTraits t{};
  // The native API sends supported modes as static entity info. Mode requests
  // incompatible with the current global Air mode are rejected separately.
  t.set_supported_modes({climate::CLIMATE_MODE_OFF, climate::CLIMATE_MODE_HEAT, climate::CLIMATE_MODE_COOL});
  // No fan mode is decoded by the Aldes protocol implementation.
  t.set_supported_fan_modes({});
  t.add_feature_flags(climate::CLIMATE_SUPPORTS_CURRENT_TEMPERATURE);
  t.set_visual_min_temperature(parent_?parent_->temperature_limits()[0]:16); t.set_visual_max_temperature(parent_?parent_->temperature_limits()[3]:31);
  // Aldes ATec 14.5/17-2271_V9 §2.2.3.2: 1 °C setpoint increments.
  t.set_visual_target_temperature_step(1.0f);
  t.set_visual_current_temperature_step(0.5f);
  return t;
}
void ZoneClimate::control(const climate::ClimateCall &call) {
  if (call.get_preset().has_value() || !call.get_custom_preset().empty()) {
    parent_->zone_message(zone_, "Not sent. This setting is not supported."); ESP_LOGW(TAG, "Zone preset unsupported"); return;
  }
  if (call.get_mode().has_value()) {
    if (call.get_target_temperature().has_value())
      parent_->request_zone_mode(zone_, *call.get_mode(), *call.get_target_temperature());
    else parent_->request_zone_mode(zone_, *call.get_mode());
    return;
  }
  if (call.get_target_temperature().has_value()) parent_->request_setpoint(zone_, *call.get_target_temperature());
}
void ZoneClimate::init_memory() {
  preference_ = this->make_entity_preference<uint32_t>(0xA1248F31U);
  uint32_t stored=0;
  if (preference_.load(&stored) && (stored >> 16) == 0xA124 && (stored & 0xFFFF) >= 500 && (stored & 0xFFFF) <= 3500)
    remembered_ = persisted_ = uint16_t(stored);
}
void ZoneClimate::remember(uint16_t value) {
  if (value < 500 || value > 3500) return;
  remembered_ = value;
  if (value == persisted_) return;
  const uint32_t stored = 0xA1240000U | value;
  if (preference_.save(&stored)) { persisted_ = value; preference_failure_reported_ = false; }
  else {
    if (!preference_failure_reported_ && parent_ != nullptr) parent_->zone_message(zone_, "Temperature could not be saved. Check gateway storage.");
    preference_failure_reported_ = true; ESP_LOGW(TAG, "Could not save confirmed zone target");
  }
}
void ZoneClimate::observed(const Report21 *r, float temperature) {
  const bool had_fan = fan_mode.has_value() || has_custom_fan_mode();
  fan_mode.reset();
  clear_custom_fan_mode_();
  if (r == nullptr || r->air > 8 ||
      (r->setpoints[zone_] != 0 && (r->setpoints[zone_] < 500 || r->setpoints[zone_] > 3500))) {
    if (!has_state()) return;
    current_temperature = target_temperature = NAN;
    set_has_state(false);
    state_callback_.call(*this);
#if defined(USE_CONTROLLER_REGISTRY) && defined(USE_CLIMATE)
    ControllerRegistry::notify_climate_update(this);
#endif
    return;
  }
  const bool individual_off = r->setpoints[zone_] == 0;
  const float target = individual_off ? (remembered_ ? remembered_ / 100.0f : NAN) : r->setpoints[zone_] > 0 && r->setpoints[zone_] <= 3500 ? r->setpoints[zone_] / 100.0f : NAN;
  const auto next_mode = (r->air == 0 || individual_off) ? climate::CLIMATE_MODE_OFF : r->air < 5 ? climate::CLIMATE_MODE_HEAT : climate::CLIMATE_MODE_COOL;
  if (!had_fan && has_state() && same_float(current_temperature, temperature) && same_float(target_temperature, target) && mode == next_mode) return;
  current_temperature = temperature;
  target_temperature = target;
  mode = next_mode;
  // No action / louver position is inferred from mode or temperature.
  publish_state();
}
void ModeSelect::control(const std::string &value) {
  const auto index = index_of(value);
  if (index.has_value()) parent_->request_mode(ecs_, uint8_t(*index));
  else parent_->user_message(ecs_ ? "Hot water mode: Not sent. Select a valid mode." : "Air mode: Not sent. Select a valid mode.");
}
void ModeSelect::invalidate() {
  if (!has_state()) return;
  set_has_state(false); state_callback_.call(active_index_);
#if defined(USE_CONTROLLER_REGISTRY) && defined(USE_SELECT)
  ControllerRegistry::notify_select_update(this);
#endif
}
void RecoverySwitch::write_state(bool state) { parent_->set_automatic_recovery(state); publish_state(state); }
void VacationProgramButton::press_action() { parent_->request_vacation_program(); }
void VacationClearButton::press_action() { parent_->request_vacation_clear(); }
void PongButton::press_action() { parent_->user_message(parent_->request_ack(0x4A) ? "Connection check requested." : "Connection check: Not sent. Wait and try again."); }
void AckButton::press_action() { parent_->user_message(parent_->request_ack(page_) ? "Diagnostic request accepted." : "Diagnostic request: Not sent. Wait and try again."); }
// Application polling runs only after the loop has drained USB events.
bool AldesUSB::load_return_() {
  nvs_handle_t handle;
  if(nvs_open("aldes_usb",NVS_READWRITE,&handle)!=ESP_OK) return false;
  size_t size=sizeof(return_journal_);
  const auto result=nvs_get_blob(handle,"return",&return_journal_,&size); nvs_close(handle);
  if(result==ESP_ERR_NVS_NOT_FOUND) {return_journal_=ReturnJournal{};return true;}
  // Keep recognizing legacy half-degree journals so reconciliation can preserve
  // pending restoration evidence after an upgrade. New nudges use 1 degree.
  const int delta=std::abs(int(return_journal_.original)-int(return_journal_.temporary));
  const bool valid=result==ESP_OK && size==sizeof(return_journal_) && return_journal_.version==1 && return_journal_.phase<=2 &&
      (!return_journal_.phase || (return_journal_.original>=500 && return_journal_.original<=3500 &&
       (delta==50 || delta==100) && return_journal_.mode>=1 && return_journal_.mode<=8));
  if(valid) {saved_return_=return_journal_;saved_return_valid_=true;}
  return valid;
}
bool AldesUSB::save_return_() {
  if(saved_return_valid_ && return_journal_.original==saved_return_.original && return_journal_.temporary==saved_return_.temporary &&
     return_journal_.phase==saved_return_.phase && return_journal_.mode==saved_return_.mode) return persistence_ok_;
  nvs_handle_t handle;
  if(!persistence_ok_ || nvs_open("aldes_usb",NVS_READWRITE,&handle)!=ESP_OK) {persistence_ok_=false;return false;}
  auto result=nvs_set_blob(handle,"return",&return_journal_,sizeof(return_journal_));
  if(result==ESP_OK) result=nvs_commit(handle);
  nvs_close(handle);
  if(result!=ESP_OK) {persistence_ok_=false;user_message("Return journal error. Automatic acquisition suspended.");return false;}
  saved_return_=return_journal_;saved_return_valid_=true;
  return true;
}
void AcquisitionButton::press_action() { parent_->request_acquisition(action_); }
namespace {
struct LimitsCache {
  uint32_t version{2}; uint8_t aqua{0}; std::array<float,4> values{};
};
}
bool AldesUSB::valid_limits_(const std::array<float,4> &v) {
  for(float value:v) if(!std::isfinite(value) || value<5 || value>35 || std::fabs(value*2-std::round(value*2))>0.001f) return false;
  return v[0]<v[1] && v[2]<v[3];
}
bool AldesUSB::load_limits_() {
  if(fallback_limits_set_) {setpoint_limits_=fallback_limits_;limits_source_="yaml";}
  nvs_handle_t handle;
  if(nvs_open("aldes_usb",NVS_READWRITE,&handle)!=ESP_OK) return false;
  LimitsCache cache;size_t size=sizeof(cache);
  auto result=nvs_get_blob(handle,"limits",&cache,&size);nvs_close(handle);
  if(result==ESP_ERR_NVS_NOT_FOUND) return true;
  if(result!=ESP_OK || size!=sizeof(cache) || cache.version!=2 || cache.aqua!=model_aqua_ || !valid_limits_(cache.values)) return true;
  setpoint_limits_=cache.values;limits_source_="persistent";saved_limits_=cache.values;saved_limits_valid_=true;return true;
}
void AldesUSB::invalidate_technical_() {
  for(auto &raw : raw_sensors_) if(raw.sensor && raw.page==0x24) raw.sensor->invalidate();
  for(unsigned i=6;i<secondary_sensors_.size();i++)
    if((i<=11 || (i>=22 && i<=30) || i>=82) && secondary_sensors_[i]) secondary_sensors_[i]->invalidate();
}
void AldesUSB::observe_limits_(const std::array<float,4> &values) {
  if(!valid_limits_(values)) {ESP_LOGW(TAG,"Invalid report 0x22 temperature limits ignored");return;}
  setpoint_limits_=values;limits_seen_=true;limits_source_="report_22";
  if((saved_limits_valid_ && saved_limits_==values) || !persistence_ok_) return;
  LimitsCache cache;
  cache.aqua=model_aqua_;cache.values=values;
  nvs_handle_t handle;
  if(nvs_open("aldes_usb",NVS_READWRITE,&handle)!=ESP_OK) {ESP_LOGW(TAG,"Cannot persist PAC temperature limits");return;}
  auto result=nvs_set_blob(handle,"limits",&cache,sizeof(cache));
  if(result==ESP_OK) result=nvs_commit(handle);
  nvs_close(handle);
  if(result!=ESP_OK) ESP_LOGW(TAG,"Cannot persist PAC temperature limits; current limits retained");
  else {saved_limits_=values;saved_limits_valid_=true;}
}
bool AldesUSB::request_acquisition(uint8_t page) {
  const uint32_t now=now_ms();
  if(page==0x21) {
    if(return_journal_.phase) {user_message("Return transaction in progress. Waiting for confirmation.");return true;}
    if(acquisition_phase_==WAIT_STABLE) {finish_acquisition_(now);user_message("Queued acquisition cancelled. Normal operation active.");return true;}
    if(acquisition_phase_==TECHNICAL || acquisition_phase_==MONITORING) {acquisition_phase_=TECHNICAL;acquisition_started_=now;stop_monitoring_=true;invalidate_technical_();user_message("Return to normal operation requested.");return true;}
    if(session_.available(now)) {user_message("Normal operation active.");return true;}
    if(acquisition_phase_) {user_message("Another operation is in progress. Try again.");return false;}
  }
  if(page!=0x20 && page!=0x22 && page!=0x23 && page!=0x24 && page!=0x21) return false;
  uint16_t target=0,current=0;
  const bool resuming=page==0x21 && session_.report24_k1(now,current);
  if(!resuming) current=session_.report.setpoints[0];
  auto refused=[&](const char *reason) { user_message(std::string("Acquisition not started: ")+reason+"."); return false; };
  if(shutting_down_) return refused("gateway is shutting down");
  if(has_pending_settings_()) return refused("user settings are waiting");
  if(acquisition_phase_ || session_.pending() || ack_active_ || manual_tx_pending_) return refused("another operation is in progress");
  if(!persistence_ok_) return refused("persistent storage is unavailable");
  if(restart_waiting_) return refused("USB restart is in progress");
  if(!usb::mounted()) return refused("USB is not connected");
  if(!usb::idle()) return refused("USB transport is busy");
  if(usb::pending_events()) return refused("USB events are awaiting processing");
  if(!resuming && !session_.available(now)) return refused("PAC report 0x21 is not ready or stabilized");
  const char *reason=nullptr;
  if(!return_target_(current,target,&reason)) return refused(reason);
  if(!resuming) {
    if(!last_valid_ || session_.active_page==0 || now-last_valid_at_>(session_.active_page==0x20 ? 100000U : protocol::FRESH_MS))
      return refused("no recent valid PAC report for the control request");
    if(usb::generation()!=transport_generation_) return refused("USB connection changed; waiting for synchronization");
  }
  acquisition_suspended_=false;requested_page_=page;requested_seen_=false;stop_monitoring_=resuming;acquisition_response_seen_=false;
  if(!resuming && (!session_.ready(now) || (ack_used_ && now-ack_last_<5000))) {
    acquisition_phase_=WAIT_STABLE;acquisition_started_=now;acquisition_controls_=0;queued_generation_=transport_generation_;
    user_message("Acquisition queued. Waiting for report 0x21 to stabilize.");
    return true;
  }
  if(!resuming && !request_ack(0x21,AckOrigin::CONTROLLER)) {requested_page_=0;return refused("control request could not be submitted; check USB and retry");}
  acquisition_phase_=TECHNICAL;acquisition_started_=now;acquisition_controls_=resuming?0:1;
  technical24_seen_=resuming;technical24_at_=resuming?now-20000:now;
  user_message(resuming?"Returning to normal operation.":"Acquisition started. User commands temporarily unavailable.");
  return true;
}

bool AldesUSB::return_target_(uint16_t current,uint16_t &target,const char **reason) const {
  auto refused=[&](const char *message) { if(reason) *reason=message; return false; };
  if(!zones_[0].enabled) return refused("K1 is not configured");
  if(!current) return refused("K1 is off or has no active setpoint");
  if(current%100) return refused("K1 setpoint is not in 1 degree steps");
  if(session_.report.air<1 || session_.report.air>8) return refused("PAC air mode is off or unknown");
  const bool cool=session_.report.air>=5;

  const float low=setpoint_limits_[cool?2:0], high=setpoint_limits_[cool?3:1];
  if(!std::isfinite(low) || !std::isfinite(high) || low<5 || high>35 || low>=high) return refused("effective temperature limits are invalid");
  if(current<low*100 || current>high*100) return refused("K1 setpoint is outside the effective temperature limits");
  const int preferred=int(current)+(cool?100:-100);
  for(int candidate : {preferred,int(current)+(cool?-100:100)}) {
    if(candidate>=low*100 && candidate<=high*100) {target=uint16_t(candidate);return true;}
  }
  return refused("no 1 degree K1 variation fits the effective temperature limits");
}
void AldesUSB::finish_acquisition_(uint32_t now,bool suspended) {
  return_stable_valid_=false;
  acquisition_phase_=ACQ_IDLE; acquisition_finished_=now;acquisition_finished_valid_=true;
  acquisition_suspended_=suspended; technical24_seen_=false;
  // Acquisition ownership ends here; a deliberate developer hold is independent.
  if(suspended) {suspension_message_=true;user_message(std::string("Acquisition suspended: ")+return_failure_+". Check active report and K1.");}
  else if(requested_page_) user_message(requested_seen_ ? "Acquisition complete. Normal operation restored." : "Partial acquisition. Normal operation restored; requested report not received.");
  else if(suspension_message_) user_message("Normal operation restored. Acquisition stopped.");
  if(!suspended) suspension_message_=false;
  requested_page_=0;stop_monitoring_=false;acquisition_response_seen_=false;
}
bool AldesUSB::user_can_interrupt_acquisition_(uint32_t now) const {
  return (acquisition_phase_==WAIT_STABLE || (acquisition_phase_==TECHNICAL && requested_page_ && !requested_seen_)) &&
     !return_journal_.phase && session_.available(now) && !session_.pending() && !ack_active_ && !manual_tx_pending_ && usb::idle();
}
void AldesUSB::cancel_retry_for_user_(uint32_t now) {
  if(user_can_interrupt_acquisition_(now)) {
    finish_acquisition_(now);
  }
}
bool AldesUSB::submit_return_(uint16_t value,bool restore,uint32_t now) {
  return_deferred_=false;return_failure_="return admission refused";
  Command command;
  const unsigned mode=restore ? return_journal_.mode : session_.report.air;
  const unsigned i=mode>=5?2:0;
  if(!usb::idle() || usb::pending_events()) {return_deferred_=true;return_failure_="USB events pending";return false;}
  auto refused=[&](const char *reason){return_failure_=reason;return false;};
  if(!persistence_ok_) return refused("persistent storage unavailable");
  if(session_.pending()) return refused("settings transaction pending");
  if(usb::generation()!=transport_generation_ || !usb::mounted()) return refused("USB generation or connection changed");
  if(!setpoint_command(0,value/100.0f,command,setpoint_limits_[i],setpoint_limits_[i+1])) return refused("target outside effective temperature limits");
  if(restore) {
    if(!session_.write_ready(now) || session_.report.air!=mode || session_.report.setpoints[0]!=return_journal_.temporary) return false;
    return_journal_.phase=2;
    if(!save_return_()) return refused("return journal commit failed");
    // NVS may block: recheck clock, events and bus generation before admission.
    now=now_ms();
    if(!usb::idle() || usb::pending_events()) {return_deferred_=true;return_failure_="USB events arrived during journal commit";return false;}
    if(!usb::mounted() || usb::generation()!=transport_generation_) return refused("USB changed during restore journal commit");
    if(!session_.begin(command,now)) return refused("restore session admission refused");
  } else {
    uint16_t current=0,target=0;
    if(!session_.report24_k1(now,current) || !return_target_(current,target) || target!=value) return false;
    return_journal_.original=current;return_journal_.temporary=value;return_journal_.phase=1;return_journal_.mode=session_.report.air;
    if(!save_return_()) return refused("return journal commit failed");
    now=now_ms();
    if(!usb::idle() || usb::pending_events()) {return_deferred_=true;return_failure_="USB events arrived during journal commit";return false;}
    if(!usb::mounted() || usb::generation()!=transport_generation_) return refused("USB changed during nudge journal commit");
    if(!session_.report24_k1(now,current) || current!=return_journal_.original) return refused("fresh report 0x24 K1 evidence changed during commit");
    if(!session_.begin_k1_variation(command,now,setpoint_limits_[i],setpoint_limits_[i+1])) return refused("nudge session admission refused");
  }
  if(!usb::submit(command.frame.bytes.data(),command.frame.size)) {session_.delivered(false,now);return refused("USB submission refused");}
  acquisition_phase_=restore?RESTORE_PENDING:NUDGE_PENDING;
  return_stable_valid_=false;
  return_watch_active_=false;
  ESP_LOGW(TAG,"Automatic return K1=%u, restoring=%u; awaiting delivery and report 0x21",unsigned(value),restore);
  return true;
}
void AldesUSB::service_acquisition_(uint32_t now) {
  const bool idle=usb::mounted() && usb::idle() && !usb::pending_events() && usb::generation()==transport_generation_ &&
      !restart_waiting_ && persistence_ok_ &&
      !session_.pending() && !ack_active_ && !manual_tx_pending_;
  // Reconciliation owns the component even when automatic polling is disabled.
  if(return_journal_.phase && !acquisition_phase_) acquisition_phase_=RECONCILE;
  if(acquisition_phase_>=NUDGE_PENDING) {
    if(session_.pending()) return;
    if(!idle || !session_.available(now)) {
      return_stable_valid_=false;
      if(now-acquisition_started_>300000) {acquisition_suspended_=true;user_message("K1 restoration unresolved. Waiting for fresh report 0x21; check K1.");}
      return;
    }
    const auto current=session_.report.setpoints[0];
    if(current==return_journal_.original || current!=return_journal_.temporary) {
      // Never overwrite a different externally observed target.
      return_journal_.phase=0;
      if(!save_return_()) {acquisition_suspended_=true;return;}
      finish_acquisition_(now);return;
    }
    if(acquisition_phase_==RESTORE_PENDING || (return_journal_.phase==2 && !return_deferred_)) {
      // Restore was already submitted (possibly before reboot). No replay.
      acquisition_suspended_=true;
      user_message("K1 restoration not confirmed. Check K1; no automatic replay.");return;
    }
    if(session_.report.air!=return_journal_.mode) {
      return_stable_valid_=false;
      acquisition_suspended_=true;user_message("K1 restoration needs attention: mode changed.");return;
    }
    // Experimental pacing: let the temporary target propagate before restoring.
    // Require matching fresh observations spanning 60 s, including after reboot.
    if(!return_stable_valid_) {
      return_stable_since_=session_.report_at;return_stable_valid_=true;
      user_message("Temporary K1 confirmed. Waiting for 60 seconds of stability before restoration.");
    }
    if(session_.report_at-return_stable_since_<60000U) return;
    // After a nudge timeout or reboot, fresh observations are required before restoration.
    if(!session_.write_ready(now)) return;
    if(!submit_return_(return_journal_.original,true,now) && !return_deferred_) {acquisition_suspended_=true;user_message(std::string("Restoration refused: ")+return_failure_);}
    return;
  }
  if(acquisition_phase_==MONITORING) {
    if(session_.active_page==0x21 && session_.available(now)) {
      finish_acquisition_(now);
    } else if(!usb::mounted() || !last_valid_ || !report_seen_[3] || now-report_seen_at_[3]>60000) {
      return_failure_="technical report stale or USB unavailable";finish_acquisition_(now,true);
    } else if(session_.active_page!=0x24) {
      return_failure_="technical monitoring interrupted by another report";finish_acquisition_(now,true);
    }
    return;
  }
  if(acquisition_phase_ && !session_.pending() && !manual_tx_pending_ &&
     (!usb::mounted() || now-acquisition_started_>=(stop_monitoring_ ? 90000U : 540000U))) {
    finish_acquisition_(now,true);return;
  }
  if(acquisition_phase_) {
    if(acquisition_phase_==WAIT_STABLE) {
      if(now-acquisition_started_>=360000) {finish_acquisition_(now);return;}
      if(usb::generation()!=queued_generation_) {finish_acquisition_(now,true);return;}
      if(!session_.available(now)) {finish_acquisition_(now,true);return;}
      uint16_t target=0;
      if(!return_target_(session_.report.setpoints[0],target)) {finish_acquisition_(now);return;}
      if(!idle || !session_.ready(now) || (ack_used_ && now-ack_last_<5000)) return;
      if(request_ack(0x21,AckOrigin::CONTROLLER)) {
        acquisition_phase_=TECHNICAL;acquisition_controls_=1;
        user_message("Acquisition started. User commands temporarily unavailable.");
      } else {finish_acquisition_(now,true);}
      return;
    }
    if(!idle) return;
    if(session_.available(now)) {
      // Only retry a manual request after a delivered control produced valid RX.
      // Never retry a timed-out/uncertain control or a K1 return transaction.
      if(acquisition_phase_!=TECHNICAL || !requested_page_ || requested_page_==0x21 ||
         requested_seen_ || stop_monitoring_ || !acquisition_response_seen_) {
        finish_acquisition_(now);return;
      }
      if(now-acquisition_started_>=360000 || acquisition_controls_>=6) {finish_acquisition_(now);return;}
      uint16_t target=0;
      if(!return_target_(session_.report.setpoints[0],target)) {finish_acquisition_(now);return;}
      if(!session_.ready(now) || now-ack_last_<5000) return;
      if(request_ack(0x21,AckOrigin::CONTROLLER)) {
        acquisition_controls_++;acquisition_response_seen_=false;
        user_message("Requested report not received. Retrying after normal operation stabilized.");
      }
      return;
    }
    if(acquisition_phase_<=ENERGY_RETURN) {
      if(session_.active_page==0x26 && now-ack_last_>=5000 && acquisition_phase_==ENERGY_REQUESTED) {
        if(request_ack(0x26,AckOrigin::CONTROLLER)) acquisition_phase_=ENERGY_RETURN;
      } else if(session_.active_page!=0x26) finish_acquisition_(now,true);
      if(acquisition_phase_ && now-acquisition_started_>=180000) finish_acquisition_(now,true);
      return;
    }
    if(session_.active_page==0x24) {
      if(!technical24_seen_) return;
      if(!stop_monitoring_ && now-technical24_at_<20000) return;
      uint16_t current=0,target=0;
      return_failure_="fresh K1 or admissible variation unavailable";
      if(!session_.report24_k1(now,current) || !return_target_(current,target)) {finish_acquisition_(now,true);return;}
      if(!submit_return_(target,false,now)) {
        ESP_LOGW(TAG,"Return refused: %s",return_failure_);
        if(!return_deferred_ || now-acquisition_started_>=90000) finish_acquisition_(now,true);
      }
      return;
    }
    if(now-acquisition_started_>=360000 || acquisition_controls_>=6) {finish_acquisition_(now,true);return;}
    // Use evidence from the active report, not the requested destination.
    if(now-last_valid_at_<1000 || now-last_valid_at_>1500 || now-ack_last_<5000) return;
    const uint8_t page=session_.active_page;
    if(page==0x20 || page==0x22 || page==0x23) {
      const unsigned index=page==0x20?0:page==0x22?1:2;
      if(!report_seen_[index] || report_seen_at_[index]!=last_valid_at_) {finish_acquisition_(now,true);return;}
      if(request_ack(page,AckOrigin::CONTROLLER)) acquisition_controls_++;
    } else finish_acquisition_(now,true);
    return;
  }
  if(!idle || acquisition_suspended_ || has_pending_settings_() || manual_hold_ || !session_.ready(now) ||
     (acquisition_finished_valid_ && now-acquisition_finished_<60000)) return;
  // Energy is the only periodic acquisition; first request follows stabilization.
  if(energy_interval_ && ((!report_seen_[4] && !energy_attempted_) || now-energy_last_>=energy_interval_) &&
     (!report_seen_[4] || now-report_seen_at_[4]>=energy_interval_)) {
    if(request_ack(0x25,AckOrigin::CONTROLLER)) {energy_attempted_=true;acquisition_phase_=ENERGY_REQUESTED;energy_last_=now;acquisition_started_=now;}
    return;
  }

}

void AldesUSB::setup() {
  user_message("Starting. Waiting for connection."); startup_message_ = true;
  session_.set_options(true, automatic_recovery_);
  if (recovery_switch_) recovery_switch_->publish_state(automatic_recovery_);
  for (auto &zone : zones_) if (zone.enabled && zone.climate) zone.climate->init_memory();
  persistence_ok_ = load_return_();
  if(!load_limits_()) ESP_LOGW(TAG,"Limits cache unavailable; fallback limits used");
  if (return_journal_.phase) acquisition_phase_=RECONCILE;
  if (!persistence_ok_) { session_.set_options(false, false); user_message("Storage error. Writes are disabled; check the gateway."); ESP_LOGE(TAG, "Return journal unavailable; all transmissions disabled"); }
  usb::set_detailed_tracing(detailed_logging_());
  framer_.set_callback(frame_callback_, this);
  framer_.set_rejected_callback(rejected_callback_);
  if (!usb::start()) { user_message("Connection failed. Check the gateway and cable."); ESP_LOGE(TAG, "TinyUSB driver installation failed"); mark_failed(); return; }
  transport_generation_ = usb::generation();
  publish_(now_ms()); publish_diagnostics_(now_ms());
}
void AldesUSB::on_shutdown() {
  cancel_pending_settings_("Cancelled. Gateway is shutting down.");
  invalidate_technical_();
  shutting_down_ = true; return_stable_valid_=false; session_.transport_fault(); last_valid_=false; usb::stop();
  if (control_display_.active || control_display_.refresh || published_retained_controls_) publish_(now_ms());
}
void AldesUSB::dump_config() {
  ESP_LOGCONFIG(TAG, "Aldes USB: ConnectBox 0483:5740, native GPIO19/20, ESP-IDF");
  ESP_LOGCONFIG(TAG, "  Developer: %s; bounded recovery: %s", YESNO(developer_mode_), YESNO(automatic_recovery_));
  ESP_LOGCONFIG(TAG, "  Zone temperatures use the PAC report unless an external sensor is configured");
  ESP_LOGCONFIG(TAG, "  Detailed USB/raw tracing: %s", YESNO(detailed_logging_()));
}
bool AldesUSB::request_ack(uint8_t page, AckOrigin origin) {
  const bool controlled=origin==AckOrigin::CONTROLLER;
  const uint32_t now=now_ms();
  const uint32_t freshness=session_.active_page==0x20 ? 100000U : protocol::FRESH_MS;
  if (((acquisition_phase_ || has_pending_settings_()) && !controlled) || ((page<0x20 || page>0x28) && page!=0x4A) ||
      (page==0x4A && (!ping_valid_ || session_.active_page!=0x4A)) || (!developer_mode_ && !controlled) ||
      !persistence_ok_ || shutting_down_ || restart_waiting_ || ack_active_ || manual_tx_pending_ || session_.pending() || !last_valid_ || session_.active_page==0 ||
      now-last_valid_at_>freshness || !usb::idle() || usb::pending_events() ||
      usb::generation()!=transport_generation_ || (ack_used_ && now-ack_last_<5000)) {
    if (page==0x4A && !ping_valid_) ESP_LOGW(TAG,"Pong refused: active frame is not the exact valid Ping");
    ESP_LOGW(TAG,"ACK 0x%02X refused: unavailable, busy or cooldown active",page);
    if (developer_mode_) {
      ESP_LOGD(TAG,"ACK guards developer=%u persistence=%u shutdown=%u restart=%u "
                   "active_tx=%u pending=%u session_pending=%u active_page=0x%02X fresh=%u "
                   "usb_idle=%u events=%u generation=%u cooldown=%u",
               developer_mode_,persistence_ok_,shutting_down_,restart_waiting_,
               ack_active_,manual_tx_pending_,session_.pending(),session_.active_page,
               last_valid_ && now-last_valid_at_<=freshness,usb::idle(),usb::pending_events(),
               usb::generation()==transport_generation_,ack_used_ && now-ack_last_<5000);
    }
    return false;
  }
  uint8_t command[]={0xFD,0xFA,0x08,0xFF,uint8_t(page+0x20),page,0xFE,0};
  const size_t command_size=page==0x4A ? 7 : 8;
  if (page==0x4A) {
    const uint8_t pong[]={0xFD,0xFA,0x07,0xFF,0x13,0xFE,0xF2};
    std::copy(pong,pong+7,command);
  } else protocol::seal(command,8);
  ack_active_=true; ack_delivered_=false; ack_page_=page; ack_at_=now; ack_last_=now; ack_used_=true;
  if(controlled && acquisition_phase_==TECHNICAL && requested_page_) acquisition_response_seen_=false;
  if (!controlled) manual_hold_=true;
  manual_tx_pending_=true; manual_tx_at_=now;
  if (developer_mode_) {
    ESP_LOGD(TAG,"%s 0x%02X submitted from report 0x%02X",
             page==0x4A?"Pong":"ACK",page==0x4A?0x13:page,session_.active_page);
  }
  log_frame_("Control TX",command,command_size);
  if (!usb::submit(command,command_size)) {
    manual_tx_pending_=false; ack_active_=false; ESP_LOGE(TAG,"ACK submission failed; no retry"); return false;
  }
  return true;
}
void AldesUSB::log_usb_traces_() { log_usb_traces(); }
void AldesUSB::log_frame_(const char *label, const uint8_t *data, size_t size) {
  if (!detailed_logging_()) return;
  for (size_t offset=0; offset<size; offset+=32) {
    char line[97]{};
    const auto count=std::min(size_t(32),size-offset);
    for (size_t i=0;i<count;i++) std::snprintf(line+i*3,4,"%02X ",data[offset+i]);
    ESP_LOGD(TAG,"%s +%03u: %s",label,unsigned(offset),line);
  }
}
void AldesUSB::rejected_callback_(void *context, const uint8_t *data, size_t size, const char *reason) {
  auto *self=static_cast<AldesUSB *>(context);
  if (!self->detailed_logging_()) return;
  ESP_LOGD(TAG,"Rejected RX: %s; captured=%u",reason,unsigned(size));
  self->log_frame_("Rejected RX",data,size);
}
void AldesUSB::frame_callback_(void *context, const Frame &frame) { static_cast<AldesUSB *>(context)->on_frame_(frame); }
void AldesUSB::observe_raw_sensors_(const Frame &frame) {
  // Only called after the model's existing decoder has accepted this layout.
  if(frame.opcode()==0x24 && (stop_monitoring_ || return_journal_.phase)) return;
  for(auto &raw : raw_sensors_) {
    if(!raw.sensor || raw.page!=frame.opcode()) continue;
    raw.value=raw.width==1 ? frame.bytes[raw.offset] : le16(frame.bytes.data()+raw.offset);
    // P21 publication uses the bounded energy-display policy in publish_().
    if(raw.page!=0x21) publish_changed(raw.sensor,float(raw.value));
  }
}
void AldesUSB::on_frame_(const Frame &frame) {
  if(frame.opcode()!=0x24) invalidate_technical_();
  protocol::Secondary secondary;
  if(protocol::decode_secondary(frame,model_aqua_,secondary)) {
    observe_raw_sensors_(frame);
    const uint8_t pages[]={0x20,0x22,0x23,0x24,0x26};
    for(unsigned i=0;i<5;i++) if(frame.opcode()==pages[i]) {report_seen_[i]=true;report_seen_at_[i]=frame_at_;}
    if(acquisition_phase_==TECHNICAL && frame.opcode()==0x24 && !technical24_seen_) {technical24_seen_=true;technical24_at_=frame_at_;}
    if(acquisition_phase_==TECHNICAL && requested_page_==0x24 && frame.opcode()==0x24 && !stop_monitoring_) acquisition_phase_=MONITORING;
    if(requested_page_==frame.opcode()) {requested_seen_=true;user_message(requested_page_==0x24?"Technical monitoring active. Use Report: Switch to normal monitoring (0x21) to exit.":"Requested report received. Returning to normal operation.");}
    if(secondary.page==0x22) {std::array<float,4> limits;for(unsigned i=0;i<4;i++)limits[i]=float(secondary.values[i]);observe_limits_(limits);}
    const unsigned base=secondary.page==0x20?0:secondary.page==0x22?2:secondary.page==0x24?6:12;
    for(unsigned i=0;i<secondary.count;i++) {
      if(secondary.page==0x22 && i<4) {
        std::array<float,4> limits;for(unsigned j=0;j<4;j++) limits[j]=float(secondary.values[j]);
        if(!valid_limits_(limits)) continue;
      }
      if(secondary.page==0x24 && (stop_monitoring_ || return_journal_.phase)) continue;
      unsigned index = base+i;
      if(secondary.page==0x22 && i>=4) index=i<6?20+i-4:31+i-6;
      if(secondary.page==0x24) {
        if(model_aqua_) {
          // Decoder values to shared and AquaAIR-specific entity slots.
          static constexpr unsigned indices[]={6,7,8,25,26,11,27,28,23,24,29,30,22,82,83,84,85};
          index=indices[i];
        }
        else if(i==secondary.count-1) index=22; // Shared indoor fan.
        else if(!model_aqua_ && (i==1 || i==2)) index=26+i;
        else if(!model_aqua_ && i>=3) index=23+i-3; // Shared probe entities.
      }
      const double value=secondary.values[i];
      if((secondary.page==0x24 && value==-40) || !std::isfinite(value)) { if(secondary_sensors_[index]) secondary_sensors_[index]->invalidate(); }
      else publish_changed(secondary_sensors_[index],float(value));
    }
  }
  protocol::Schedule23 schedule;
  const bool schedule_valid=protocol::decode23(frame,schedule);
  if(schedule_valid) {report_seen_[2]=true;report_seen_at_[2]=frame_at_;if(requested_page_==0x23) {requested_seen_=true;user_message("Requested report received. Returning to normal operation.");}}
  if(schedule_valid) for(unsigned program=0;program<4;program++) {
    if (program_schedules_[program] != nullptr)
      publish_changed(program_schedules_[program], format_schedule(schedule.days[program], program >= 2));
  }
  Report21 checked{};
  if (frame.opcode() == 0x21 && !decode21(frame, checked))
    rejected_callback_(this, frame.bytes.data(), frame.size, "invalid report 0x21 length or signature");
  static const uint8_t ping[]={0xFA,0xFD,0x07,0xFF,0x4A,0xFE,0xBB};
  ping_valid_ = frame.size == sizeof(ping) && std::memcmp(frame.bytes.data(),ping,sizeof(ping)) == 0;
  last_valid_ = frame.opcode() != 0x21 || decode21(frame, checked);
  if (last_valid_) last_valid_at_ = frame_at_;
  if (ack_active_ && ack_delivered_ && last_valid_) {
    if(acquisition_phase_==TECHNICAL && requested_page_) acquisition_response_seen_=true;
    ack_rx_page_=frame.opcode(); ack_active_=false;
    ESP_LOGD(TAG,"ACK 0x%02X observed report 0x%02X after %lu ms",ack_page_,ack_rx_page_,(unsigned long)(frame_at_-ack_at_));
  }
  if (recovery_observation_pending_ && last_valid_) {
    ESP_LOGI(TAG, "Recovery ACK 0x%02X: observed report 0x%02X after USB delivery", recovery_observed_page_, frame.opcode());
    recovery_next_report_=frame.opcode();
    recovery_observation_pending_=false;
    publish_recovery_diagnostic_("report observed");
  }
  const auto before_status=session_.status;
  const auto before_sequence = session_.report_sequence;
  if(return_stable_valid_ && (!session_.available(frame_at_) || frame.opcode()!=0x21 || !last_valid_ ||
      checked.setpoints[0]!=return_journal_.temporary || checked.air!=return_journal_.mode))
    return_stable_valid_=false;
  session_.observe(frame, frame_at_);
  if(session_.report_sequence!=before_sequence) observe_raw_sensors_(frame);
  if (session_.report_sequence != before_sequence) observe_pending_settings_();
  if (frame.opcode() == 0x21 && !last_valid_) {
    recovering_message_ = true; user_message("Connection problem. Waiting for recovery checks.");
  }
  if (session_.report_sequence != before_sequence) {
    if (session_.ready(frame_at_)) recovery_announced_ = false;
    if (recovering_message_) recovery_message_();
    else if (startup_message_ && session_.write_ready(frame_at_)) user_message("Connected. Ready.");
  }
  update_transaction_message_(before_status);
  if(before_status!=session_.status && session_.status==CommandStatus::CONFIRMED &&
      acquisition_phase_==RESTORE_PENDING && return_journal_.phase==2 &&
      session_.command().kind==CommandKind::SETPOINT && session_.command().zone==0 &&
      session_.command().value==return_journal_.original) {
    // Independent RAM-only observation; the transaction remains confirmed and
    // journal reconciliation can finish normally. This never schedules a write.
    return_watch_started_=frame_at_;return_watch_temporary_=return_journal_.temporary;
    return_watch_active_=true;
  }
  if (session_.report_sequence != before_sequence) {
    control_display_.observe(session_.report);
    if (session_.report.air <= 8) for (size_t i=0;i<zones_.size();i++) {
      if (zones_[i].enabled && zones_[i].climate &&
          !(session_.pending() && session_.command().kind == CommandKind::SETPOINT && session_.command().zone == i))
        zones_[i].climate->remember(session_.report.setpoints[i]);
    }
  }

  if(before_status!=session_.status && session_.status==protocol::CommandStatus::CONFIRMED) ESP_LOGI(TAG,"Settings confirmed by new matching report 0x21 (USB completion alone was not sufficient)");

  if(return_watch_active_) {
    if(frame_at_-return_watch_started_>60000U) return_watch_active_=false;
    else if(session_.report_sequence!=before_sequence && session_.report.setpoints[0]==return_watch_temporary_) {
      return_watch_active_=false;
      ESP_LOGW(TAG,"K1 reverted to temporary setpoint %u within 60 seconds of restoration; no automatic rewrite",unsigned(return_watch_temporary_));
      user_message("K1 reverted to the temporary setpoint after restoration. Check the thermostat or PAC interface; no automatic rewrite.");
    }
  }

  if (manual_hold_ && !ack_active_ && !manual_tx_pending_ && session_.ready(frame_at_))
    manual_hold_ = false;

  if (developer_mode_) {
    ESP_LOGD(TAG, "RX page=0x%02X length=%u valid; reports21=%lu", frame.opcode(), frame.size,
             static_cast<unsigned long>(session_.report_sequence));
  }
  log_frame_("RAW RX",frame.bytes.data(),frame.size);
}
void AldesUSB::cancel_transport_(uint32_t now) {
  cancel_pending_settings_("Cancelled. USB connection interrupted.");
  invalidate_technical_();
  acquisition_response_seen_=false;
  const auto before = session_.status;
  if (session_.command().kind == CommandKind::RECOVERY &&
      (before == CommandStatus::USB_PENDING || before == CommandStatus::DELIVERY_UNKNOWN))
    ESP_LOGW(TAG, "Recovery ACK 0x%02X USB delivery uncertain; no replay", unsigned(session_.command().value));
  interrupt_recovery_diagnostic_();
  return_stable_valid_=false; session_.transport_fault(); session_.set_mounted(false); last_valid_=false; framer_.reset();
  recovering_message_ = true;
  if ((before == CommandStatus::USB_PENDING || before == CommandStatus::AWAITING_READBACK) &&
      session_.command().kind != CommandKind::RECOVERY) update_transaction_message_(before);
  else user_message("Connection interrupted. Check the gateway and cable.");
  if (!usb::stop()) {
    ESP_LOGE(TAG, "USB controller shutdown failed; restart disabled"); mark_failed(); return;
  }
  restart_waiting_ = true; stopped_at_ = now;
  ESP_LOGW(TAG, "USB transfer aborted; delivery unknown; no replay. USB restart in 30 s");
}
void AldesUSB::loop() {
  if (shutting_down_) return;
  uint32_t now = now_ms();
  usb::service_diagnostics();
  log_usb_traces_();
  if (now - budget_window_ >= 3600000) {
    budget_window_ = now; usb_restarts_ = 0;
    ESP_LOGI(TAG, "USB restart allowance renewed");
  }
  if (restart_waiting_ && now - stopped_at_ >= 30000 && persistence_ok_ && usb_restarts_ < 3) {
    usb_restarts_++;
    restart_waiting_ = false;
    if (!usb::start()) { user_message("Connection failed. Check the gateway and cable."); ESP_LOGE(TAG, "USB restart failed"); mark_failed(); return; }
    ESP_LOGI(TAG, "USB restarted without replaying a command");
  }
  const bool was_pending = session_.pending();
  const auto status_at_start = session_.status;
  const uint32_t generation = usb::generation();
  if (transport_generation_ != generation) {
    cancel_pending_settings_("Cancelled. USB connection changed.");
    transport_generation_ = generation;
    interrupt_recovery_diagnostic_();
    acquisition_response_seen_=false;
    session_.set_mounted(false); last_valid_=false; framer_.reset();
  }
  session_.set_mounted(usb::mounted());
  if (connection_seen_ && !usb::mounted()) {
    recovering_message_ = true;
    if (!was_pending) user_message("Connection lost. Check the gateway and cable.");
    connection_seen_ = false;
  } else if (usb::mounted()) connection_seen_ = true;
  if (!usb::mounted()) { last_valid_=false; if (ack_active_) { ack_active_=false; ESP_LOGE(TAG,"ACK interrupted by USB disconnect; no retry"); } }
  if (manual_tx_pending_ && !usb::mounted()) {
    manual_tx_pending_ = false; ESP_LOGE(TAG, "Manual page-control USB disconnected; delivery unknown, no retry");
    cancel_transport_(now);
  }

  if (was_pending && session_.status == CommandStatus::DELIVERY_UNKNOWN) {
    // Suspend/cable removal may not reset the controller. Remove a previously
    // armed IN packet now, so a later host resume cannot deliver an old request.
    cancel_transport_(now);
  }
  const auto stats = usb::stats();
  const uint32_t errors = stats.rx_errors + stats.rearm_errors;
  if (stats.overflows != seen_overflows_ || errors != seen_errors_) {
    cancel_pending_settings_("Cancelled. USB receive continuity lost.");
    acquisition_response_seen_=false;
    recovering_message_ = true; if (!session_.pending()) user_message("Connection problem. Waiting for recovery checks.");
    interrupt_recovery_diagnostic_();
    seen_overflows_ = stats.overflows; seen_errors_ = errors;
    if (manual_tx_pending_) { manual_tx_pending_ = false; ESP_LOGE(TAG, "Manual page-control receive gap; delivery unknown, no retry"); cancel_transport_(now); }
    return_stable_valid_=false; session_.transport_fault(); last_valid_=false; framer_.reset();
    // Discard every buffered packet after a gap, not just the missing fragment.
    usb::Event discarded;
    while (usb::pop(discarded)) {}
    if (session_.status == CommandStatus::DELIVERY_UNKNOWN) cancel_transport_(now);
  }
  usb::Event event;
  while (usb::pop(event)) {
    if (event.generation != transport_generation_) continue;
    if (event.kind == usb::EventKind::PACKET) {
      frame_at_ = event.at;
      const uint32_t failures = framer_.invalid + framer_.truncated;
      const auto expected_interruptions = framer_.resynchronized_frames;
      const auto old_checksums = framer_.checksum_errors;
      framer_.feed_packet(event.data, event.size, event.at);
      if (framer_.invalid + framer_.truncated - failures != framer_.resynchronized_frames - expected_interruptions) {
        interrupt_recovery_diagnostic_();
        acquisition_response_seen_=false;
        recovering_message_ = true; if (!session_.pending()) user_message("Connection problem. Waiting for recovery checks.");
        if (manual_tx_pending_) { manual_tx_pending_ = false; ESP_LOGE(TAG, "Manual page-control invalid frame; delivery unknown, no retry"); cancel_transport_(now); }
        const auto before = session_.status;
        const bool single_checksum = framer_.checksum_errors - old_checksums == 1 &&
            framer_.invalid + framer_.truncated - failures == 1;
        return_stable_valid_=false; session_.application_rx_fault(single_checksum); last_valid_=false;
        if (!session_.readback_can_restore_writes(event.at))
          cancel_pending_settings_("Cancelled. Invalid PAC data; recovery required.");
        ESP_LOGW(TAG, "Application RX framing rejected: command %s -> %s; RX packet size=%u at=%lu; no replay",
                 command_status_name(before), command_status_name(session_.status), unsigned(event.size), (unsigned long)event.at);
        log_frame_("Trigger RX packet",event.data,event.size);
        if (session_.status == CommandStatus::DELIVERY_UNKNOWN) { ESP_LOGW(TAG,"USB stop reason: framing before delivery confirmation"); cancel_transport_(now); break; }
      }
    } else if (event.kind == usb::EventKind::RESET) {
      interrupt_recovery_diagnostic_();
      cancel_pending_settings_("Cancelled. USB connection reset.");
      acquisition_response_seen_=false;
      if (manual_tx_pending_) { manual_tx_pending_ = false; ack_active_=false; ESP_LOGE(TAG, "Manual page-control USB reset; delivery unknown, no retry"); }
      const bool pending_before_reset = session_.pending();
      framer_.reset();
      return_stable_valid_=false;
      if (event.initial_reset) {
        session_.initial_bus_reset();
        if (session_.recovery_stabilizing()) { recovering_message_ = true; if (!session_.pending()) user_message("Connection restarted. Waiting for recovery checks."); }
      }
      else { recovering_message_ = true; if (!session_.pending()) user_message("Connection restarted. Waiting for recovery checks."); session_.transport_fault(); session_.set_mounted(false); session_.set_mounted(usb::mounted()); }
      if (pending_before_reset && session_.status == CommandStatus::DELIVERY_UNKNOWN) { cancel_transport_(now); break; }
    } else if (event.kind == usb::EventKind::TX_DONE) {
      if (manual_tx_pending_) {
        manual_tx_pending_ = false;
        if (ack_active_) {
          ack_delivered_ = true;
          ESP_LOGD(TAG, "ACK 0x%02X USB delivery confirmed after %lu ms", ack_page_,
                   (unsigned long) (event.at - ack_at_));
        } else {
          ESP_LOGI(TAG, "Manual page-control USB delivery confirmed; awaiting observation only");
        }
      }
      else {
        const auto previous = session_.status;
        if (previous == CommandStatus::USB_PENDING && session_.command().kind == CommandKind::RECOVERY) {
          recovery_observed_page_=uint8_t(session_.command().value); recovery_observation_pending_=true;
          recovery_delivery_="USB confirmed";
          publish_recovery_diagnostic_("awaiting report");
          ESP_LOGI(TAG, "Recovery ACK 0x%02X USB delivery confirmed", recovery_observed_page_);
        }
        session_.delivered(true, event.at);
        if (previous == CommandStatus::USB_PENDING && session_.status == CommandStatus::AWAITING_READBACK)
          command_message_(session_.command(), "Sent. Waiting for confirmation.");
        ESP_LOGI(TAG, "Session USB delivery complete; result: %s", command_status_name(session_.status));
      }
    } else if (event.kind == usb::EventKind::TX_FAILED || event.kind == usb::EventKind::RX_ERROR) {
      if (manual_tx_pending_) { manual_tx_pending_ = false; ack_active_=false; ESP_LOGE(TAG, "Manual page-control USB failure; no retry"); }
      ESP_LOGW(TAG,"USB stop reason: %s",event.kind==usb::EventKind::TX_FAILED?"TX_FAILED":"RX_ERROR");
      session_.delivered(false, event.at); cancel_transport_(now); break;
    }
  }
  // RX callbacks can install timestamps newer than the loop-entry snapshot.
  // Never expire or age those records using a pre-drain time.
  now = now_ms();
  const auto before_expiry = framer_.truncated;
  framer_.expire(now);
  if (framer_.truncated != before_expiry) {
    interrupt_recovery_diagnostic_();
    cancel_pending_settings_("Cancelled. Incomplete PAC data; recovery required.");
    recovering_message_ = true; if (!session_.pending()) user_message("Connection problem. Waiting for recovery checks.");
    return_stable_valid_=false; session_.application_rx_fault(false); last_valid_ = false;
    if (session_.status == CommandStatus::DELIVERY_UNKNOWN) cancel_transport_(now);
  }
  session_.tick(now);
  update_transaction_message_(status_at_start);
  if(return_watch_active_ && now-return_watch_started_>60000U) return_watch_active_=false;
  if (manual_tx_pending_ && now - manual_tx_at_ >= protocol::TX_TIMEOUT_MS) {
    manual_tx_pending_ = false; ack_active_=false; ESP_LOGE(TAG, "Manual page-control USB delivery timeout; no retry"); cancel_transport_(now);
  }
  if (ack_active_ && now-ack_at_ >= 180000) { ack_active_=false; ESP_LOGW(TAG,"ACK timed out without complete result; no retry"); }
  if (session_.usb_timed_out(now)) { ESP_LOGW(TAG,"USB stop reason: pending TX deadline"); cancel_transport_(now); }

  service_acquisition_(now);
  if(!usb::mounted() || !last_valid_ || session_.active_page!=0x24 || stop_monitoring_ || return_journal_.phase ||
     !report_seen_[3] || now-report_seen_at_[3]>60000) {
    invalidate_technical_();
  }

  // Publish the terminal readback/rollback before recovery can replace command().
  if (control_display_.active && !session_.pending()) {
    if (session_.available(now) && session_.report.air <= 8 && control_display_.kind == CommandKind::SETPOINT &&
        control_display_.zone < zones_.size() && zones_[control_display_.zone].climate != nullptr)
      zones_[control_display_.zone].climate->remember(session_.report.setpoints[control_display_.zone]);
    publish_(now); last_publish_ = now;
  }

  service_pending_settings_(now_ms());

  service_recovery_(now_ms());
  now = now_ms();  // Logging may have blocked since RX processing.
  if (control_display_.refresh || now - last_publish_ >= 1000 || session_.available(now) != published_available_ ||
      retain_energy_controls_(now) != published_retained_controls_) { publish_(now); last_publish_ = now; }
  if (now - last_diagnostics_ >= 1000 || writes_available_(now) != published_writable_) {
    publish_diagnostics_(now); last_diagnostics_ = now;
  }
}
void AldesUSB::interrupt_recovery_diagnostic_() {
  if (std::strcmp(recovery_delivery_, "USB pending") == 0)
    recovery_delivery_="USB delivery uncertain";
  if (recovery_observation_pending_) recovery_observation_interrupted_=true;
  recovery_observation_pending_=false;
}
void AldesUSB::publish_recovery_diagnostic_(const char *reason) {
  if (diagnostic_text_[3] == nullptr) return;
  if (std::strcmp(reason,"waiting_report21") == 0 && session_.available(now_ms()))
    reason=session_.recovery_stabilizing()?"stabilizing normal operation":"normal operation";
  char message[224];
  if (!recovery_diagnostic_page_) {
    std::snprintf(message,sizeof(message),"No automatic ACK; wait: %s",reason);
  } else {
    char next[16];
    if (recovery_observation_interrupted_) std::snprintf(next,sizeof(next),"interrupted");
    else if (recovery_next_report_) std::snprintf(next,sizeof(next),"0x%02X",recovery_next_report_);
    else std::snprintf(next,sizeof(next),"none");
    std::snprintf(message,sizeof(message),"ACK 0x%02X: %s; next report: %s; wait: %s; attempts: %u/10",
                  recovery_diagnostic_page_,recovery_delivery_,next,reason,session_.recovery_attempts);
  }
  publish_changed(diagnostic_text_[3],std::string(message));
}
const char *AldesUSB::recovery_status_(uint32_t now) const {
  if (!persistence_ok_) return "persistence_error_tx_disabled";
  if (shutting_down_) return "gateway_shutting_down";
  if (restart_waiting_) return "usb_off_restart_pending";
  if (manual_hold_) return "manual_control";
  if (return_journal_.phase) return "restoring_setpoint";
  if (acquisition_phase_ || ack_active_ || manual_tx_pending_) return "protocol_transaction";
  if (!usb::mounted()) return "usb_not_mounted";
  if (!usb::idle()) return "recovery_transport_busy";
  if (usb::pending_events() || usb::generation() != transport_generation_) return "recovery_usb_events_pending";
  return session_.recovery_status(now);
}
void AldesUSB::service_recovery_(uint32_t now) {
  const char *reason = recovery_status_(now);
  if (std::strcmp(reason, recovery_wait_reason_) != 0) {
    if (automatic_recovery_ && session_.active_page != 0x21)
      ESP_LOGI(TAG, "Recovery: %s (report 0x%02X, submissions %u/10)", reason, session_.active_page, session_.recovery_attempts);
    if (recovering_message_ && std::strcmp(reason, "recovery_rate_limited") == 0) {
      recovery_paused_message_ = true;
      user_message("Connection recovery paused. It will retry automatically later.");
    }
    recovery_wait_reason_ = reason;
  }
  publish_recovery_diagnostic_(reason);
  if (std::strcmp(reason, "recovery_ready") != 0) return;
  Command recovery;
  if (!session_.next_recovery(recovery, now)) return;
  ESP_LOGD(TAG, "Recovery ACK 0x%02X prepared", unsigned(recovery.value));
  // Logging can block or enqueue new USB evidence. Preparation spends nothing.
  now = now_ms();
  if (std::strcmp(recovery_status_(now), "recovery_ready") != 0 ||
      !session_.recovery_evidence_current(uint8_t(recovery.value), now)) {
    recovery_diagnostic_page_=uint8_t(recovery.value); recovery_next_report_=0;
    recovery_delivery_="cancelled before submission"; recovery_observation_interrupted_=false;
    publish_recovery_diagnostic_(recovery_status_(now));
    ESP_LOGI(TAG, "Recovery ACK 0x%02X cancelled before submission: %s", unsigned(recovery.value), recovery_status_(now));
    return;
  }
  if (!usb::submit(recovery.frame.bytes.data(), recovery.frame.size)) {
    recovery_diagnostic_page_=uint8_t(recovery.value); recovery_next_report_=0;
    recovery_delivery_="not submitted"; recovery_observation_interrupted_=false;
    publish_recovery_diagnostic_("transport refused");
    ESP_LOGI(TAG, "Recovery ACK 0x%02X not submitted: transport refused", unsigned(recovery.value));
    return;
  }
  session_.recovery_submitted(recovery, now);
  recovery_diagnostic_page_=uint8_t(recovery.value); recovery_next_report_=0;
  recovery_delivery_="USB pending"; recovery_observation_interrupted_=false;
  publish_recovery_diagnostic_("awaiting USB delivery");
  ESP_LOGI(TAG, "Recovery ACK 0x%02X accepted by USB transport, submission %u/10", unsigned(recovery.value), session_.recovery_attempts);
  if (!recovery_announced_ || recovery_paused_message_) {
    recovery_announced_=true; recovery_paused_message_=false; recovering_message_=true;
    user_message("Connection recovering. Waiting for normal operation.");
  }
}
static bool vacation_local_time(uint32_t raw,time_t &epoch);
bool AldesUSB::has_pending_settings_() const {
  for (const auto &setting : pending_settings_) if (setting.active) return true;
  return false;
}
bool AldesUSB::settings_wait_allowed_(uint32_t now) const {
  const auto stats = usb::stats();
  const bool energy = acquisition_phase_ == ENERGY_REQUESTED || acquisition_phase_ == ENERGY_RETURN;
  const bool setting = session_.pending() && session_.command().kind != CommandKind::RECOVERY;
  if (!persistence_ok_ || shutting_down_ || restart_waiting_ || !usb::mounted() ||
      usb::generation() != transport_generation_ || return_journal_.phase ||
      stats.overflows != seen_overflows_ || stats.rx_errors + stats.rearm_errors != seen_errors_ ||
      (acquisition_phase_ && !energy) || (!energy && (ack_active_ || manual_tx_pending_)) ||
      (session_.pending() && !setting)) return false;
  // Retain successors through the captured checksum race only while the original
  // ordinary transaction can still restore write aptitude without recovery.
  if (setting && session_.readback_can_restore_writes(now)) return true;
  return last_valid_ && !session_.recovery_stabilizing() && session_.age(now) <= protocol::FRESH_MS &&
      (session_.available(now) || (energy && session_.active_page == 0x26));
}
bool AldesUSB::retain_energy_controls_(uint32_t now) const {
  return (acquisition_phase_ == ENERGY_REQUESTED || acquisition_phase_ == ENERGY_RETURN) &&
      now - acquisition_started_ < ENERGY_DISPLAY_MS && settings_wait_allowed_(now);
}
size_t AldesUSB::setting_slot_(CommandKind kind, uint8_t zone) {
  if (kind == CommandKind::SETPOINT) return zone;
  if (kind == CommandKind::AIR) return 6;
  if (kind == CommandKind::ECS) return 7;
  return 8; // vacation program and clear are mutually replacing intentions
}
void AldesUSB::cancel_pending_settings_(const char *reason, int slot) {
  for (size_t i = 0; i < pending_settings_.size(); i++) {
    auto &setting = pending_settings_[i];
    if (!setting.active || (slot >= 0 && size_t(slot) != i)) continue;
    setting.active = false;
    if (i < 8) control_display_.refresh |= uint8_t(1U << i);
    Command command; command.kind = setting.kind; command.zone = setting.zone;
    command_message_(command, reason);
    ESP_LOGW(TAG, "Waiting setting kind=%u zone=%u value=%u: %s", unsigned(setting.kind), unsigned(setting.zone+1), setting.value, reason);
  }
}
void AldesUSB::observe_pending_settings_() {
  const auto &report = session_.report;
  const auto &command = session_.command();
  for (size_t i = 0; i < pending_settings_.size(); i++) {
    auto &setting = pending_settings_[i];
    if (!setting.active) continue;
    const bool own = setting.predecessor_id != 0 && setting.predecessor_id == active_setting_id_ &&
        (session_.pending() || session_.status == CommandStatus::CONFIRMED);
    // A changed field is allowed only if it is the submitted predecessor's
    // expected value. Adopt it after confirmation, never from optimistic display.
    auto compatible = [&](auto current, auto &baseline, bool expected, auto value) {
      if (current == baseline) return true;
      if (!expected || current != value) return false;
      if (session_.status == CommandStatus::CONFIRMED) baseline = current;
      return true;
    };
    bool valid = true;
    if (setting.kind == CommandKind::SETPOINT || setting.kind == CommandKind::AIR)
      valid = compatible(report.air, setting.baseline.air, own && command.kind == CommandKind::AIR, uint8_t(command.value));
    if (setting.kind == CommandKind::SETPOINT)
      valid = valid && compatible(report.setpoints[setting.zone], setting.baseline.setpoints[setting.zone],
          own && command.kind == CommandKind::SETPOINT && command.zone == setting.zone, command.value);
    if (setting.kind == CommandKind::ECS)
      valid = compatible(report.ecs, setting.baseline.ecs, own && command.kind == CommandKind::ECS, uint8_t(command.value));
    if (setting.kind == CommandKind::VACATION_SET || setting.kind == CommandKind::VACATION_CLEAR) {
      const bool vacation = own && (command.kind == CommandKind::VACATION_SET || command.kind == CommandKind::VACATION_CLEAR);
      valid = compatible(report.departure, setting.baseline.departure, vacation, command.departure) &&
          compatible(report.return_date, setting.baseline.return_date, vacation, command.return_date);
    }
    if (!valid) cancel_pending_settings_("Cancelled. PAC setting or air mode changed externally.", int(i));
    if (session_.status == CommandStatus::CONFIRMED) setting.predecessor_id = 0;
  }
}
const char *AldesUSB::build_setting_(const PendingSetting &setting, Command &command, bool planned) const {
  uint8_t air = session_.report.air;
  // A mode-before-target automation may prepare a target for that requested
  // mode. Dispatch still validates against the mode actually confirmed by PAC.
  if (planned) {
    if (pending_settings_[6].active) air = uint8_t(pending_settings_[6].value);
    else if (session_.pending() && session_.command().kind == CommandKind::AIR) air = uint8_t(session_.command().value);
  }
  if (setting.kind == CommandKind::SETPOINT) {
    if (setting.zone >= zones_.size() || !zones_[setting.zone].enabled)
      return "Not sent. This thermostat is not configured.";
    const uint16_t current = session_.report.setpoints[setting.zone];
    if (session_.report.air > 8 || air > 8 || (current != 0 && (current < 500 || current > 3500)))
      return "Not sent. Current zone or air mode is unknown.";
    if (setting.zone_mode && setting.value == climate::CLIMATE_MODE_OFF) {
      if (setting.explicit_target) return "Not sent. Change Off mode and temperature separately.";
      zone_off_command(setting.zone, command); return nullptr;
    }
    uint16_t target = setting.value;
    if (setting.zone_mode) {
      if (zones_[setting.zone].climate == nullptr) return "Not sent. This thermostat is not configured.";
      if (!((setting.value == climate::CLIMATE_MODE_HEAT && air >= 1 && air <= 4) ||
            (setting.value == climate::CLIMATE_MODE_COOL && air >= 5 && air <= 8)))
        return "Not sent. Use Global air mode to select heating or cooling.";
      target = setting.explicit_target ? setting.explicit_target :
          (current ? current : zones_[setting.zone].climate->remembered());
      if (!target) return "Not sent. No saved temperature; provide a target temperature in Home Assistant.";
    } else if (current == 0 && air == 0) return "Not sent. Use Global air mode to select heating or cooling.";
    const unsigned index = air >= 5 ? 2 : 0;
    if (!setpoint_command(setting.zone, target / 100.0f, command, setpoint_limits_[index], setpoint_limits_[index+1]))
      return setting.zone_mode && !setting.explicit_target ? "Not sent. Saved temperature is outside current limits." : "Not sent. Choose a valid temperature.";
  } else if (setting.kind == CommandKind::AIR) {
    if (!air_command(uint8_t(setting.value), command)) return "Not sent. This mode is not available.";
  } else if (setting.kind == CommandKind::ECS) {
    if (!model_aqua_ || ecs_ == nullptr || !ecs_command(uint8_t(setting.value), command))
      return "Not sent. This mode is not available.";
  } else if (setting.kind == CommandKind::VACATION_CLEAR) {
    command = vacation_clear_command();
  } else if (setting.kind == CommandKind::VACATION_SET) {
    time_t d, r, clock;
    if (!time_source_ || !time_source_->now().is_valid() ||
        !vacation_local_time(setting.departure, d) || !vacation_local_time(setting.return_date, r) ||
        !vacation_local_time(session_.report.clock, clock) || d <= clock ||
        d <= time_source_->now().timestamp || r <= d || !vacation_command(setting.departure, setting.return_date, command))
      return "Not sent. Check both dates, future departure and connection.";
    command.baseline = session_.report;
  } else return "Not sent. This setting is not supported.";
  return nullptr;
}
void AldesUSB::enqueue_setting_(PendingSetting setting) {
  const uint32_t now = now_ms();
  Command command; command.kind = setting.kind; command.zone = setting.zone;
  const char *reason = build_setting_(setting, command, true);
  if (reason) { session_.reject(); command_message_(command, reason); return; }
  // Only a valid intention can interrupt an existing safe acquisition wait.
  cancel_retry_for_user_(now);
  if (!settings_wait_allowed_(now)) { unavailable_message_(command); session_.reject(); return; }
  const size_t slot = setting_slot_(setting.kind, setting.zone);
  auto &waiting = pending_settings_[slot];
  const auto &active = session_.command();
  const bool same_field = session_.pending() && setting_slot_(active.kind, active.zone) == slot;
  const bool same_value = same_field && (slot == 8 ?
      command.departure == active.departure && command.return_date == active.return_date :
      (setting.zone_mode && !setting.explicit_target && setting.value != climate::CLIMATE_MODE_OFF ? active.value != 0 : command.value == active.value));
  if (same_value || (!same_field && matches(command, session_.report))) {
    waiting.active = false;
    if (slot < 8) control_display_.refresh |= uint8_t(1U << slot);
    publish_(now); last_publish_ = now;
    command_message_(command, same_value ? "This setting is already in progress." : "Already at this setting. No change needed."); return;
  }
  setting.order = waiting.active ? waiting.order : ++setting_order_;
  setting.active = true; setting.received_at = now; setting.baseline = session_.report;
  setting.predecessor_id = session_.pending() ? active_setting_id_ : 0;
  waiting = setting;
  if (slot < 8) control_display_.refresh |= uint8_t(1U << slot);
  service_pending_settings_(now);
  publish_(now_ms()); last_publish_ = now_ms();
  if (waiting.active) {
    char message[100];
    if (setting.kind == CommandKind::SETPOINT && !setting.zone_mode)
      std::snprintf(message, sizeof(message), "%.1f C queued for up to 90 seconds; latest waiting setting replaces earlier ones.", setting.value / 100.0f);
    else std::snprintf(message, sizeof(message), "Queued for up to 90 seconds; latest waiting setting replaces earlier ones.");
    command_message_(command, message);
  }
}
void AldesUSB::service_pending_settings_(uint32_t now) {
  if (!has_pending_settings_()) return;
  for (size_t i = 0; i < pending_settings_.size(); i++)
    if (pending_settings_[i].active && now - pending_settings_[i].received_at >= SETTING_WAIT_MS)
      cancel_pending_settings_("Expired. Not sent within 90 seconds.", int(i));
  if (!has_pending_settings_()) return;
  if (!settings_wait_allowed_(now)) {
    cancel_pending_settings_("Cancelled. Normal operation is unavailable; try again when ready."); return;
  }
  if (!writes_available_(now)) return;
  size_t next = pending_settings_.size();
  for (size_t i = 0; i < pending_settings_.size(); i++)
    if (pending_settings_[i].active && (next == pending_settings_.size() ||
        setting_order_ - pending_settings_[i].order > setting_order_ - pending_settings_[next].order)) next = i;
  if (next == pending_settings_.size()) return;
  const auto setting = pending_settings_[next];
  pending_settings_[next].active = false;
  if (next < 8) control_display_.refresh |= uint8_t(1U << next);
  // Detach before publishing: callbacks may submit a newer intention.
  if (!submit_setting_(setting) && !pending_settings_[next].active) pending_settings_[next] = setting;
}
void AldesUSB::request_setpoint(uint8_t zone, float temperature) {
  Command checked;
  if (!setpoint_command(zone, temperature, checked, 5, 35)) {
    checked.kind=CommandKind::SETPOINT;checked.zone=zone;
    session_.reject();command_message_(checked,"Not sent. Choose a valid temperature.");return;
  }
  PendingSetting setting;setting.kind=CommandKind::SETPOINT;setting.zone=zone;setting.value=checked.value;
  enqueue_setting_(setting);
}
void AldesUSB::request_zone_mode(uint8_t zone, climate::ClimateMode mode) {
  PendingSetting setting;setting.kind=CommandKind::SETPOINT;setting.zone=zone;setting.zone_mode=true;setting.value=mode;
  enqueue_setting_(setting);
}
void AldesUSB::request_zone_mode(uint8_t zone, climate::ClimateMode mode, float temperature) {
  Command checked;
  if (!setpoint_command(zone, temperature, checked, 5, 35)) {
    zone_message(zone, "Not sent. Choose a valid temperature."); session_.reject(); return;
  }
  PendingSetting setting;setting.kind=CommandKind::SETPOINT;setting.zone=zone;
  setting.zone_mode=true;setting.value=mode;setting.explicit_target=checked.value;
  enqueue_setting_(setting);
}
void AldesUSB::request_mode(bool ecs, uint8_t mode) {
  PendingSetting setting;setting.kind=ecs?CommandKind::ECS:CommandKind::AIR;setting.value=mode;
  enqueue_setting_(setting);
}
void AldesUSB::request_vacation_clear() {
  PendingSetting setting;setting.kind=CommandKind::VACATION_CLEAR;enqueue_setting_(setting);
}
bool AldesUSB::vacation_editable() const { return settings_wait_allowed_(now_ms()); }
static bool vacation_local_time(uint32_t raw,time_t &epoch) {
  FatDateTime d{};if(!decode_fat_datetime(raw,d)) return false;
  return vacation_local_epoch(d,epoch);
}
void VacationDateTime::observed(uint32_t raw) {
  if(dirty_) return;
  FatDateTime d{};
  if(!decode_fat_datetime(raw,d)) {if(!has_state()) return;
    year_=month_=day_=0;publish_state();
#ifdef USE_CONTROLLER_REGISTRY
    ControllerRegistry::notify_datetime_update(this);
#endif
    return;}
  if(has_state() && year_==d.year && month_==d.month && day_==d.day && hour_==d.hour && minute_==d.minute && second_==d.second) return;
  year_=d.year;month_=d.month;day_=d.day;hour_=d.hour;minute_=d.minute;second_=d.second;publish_state();
}
bool VacationDateTime::prepared(uint32_t &raw) const {
  return has_state() && encode_fat_datetime({year_,month_,day_,hour_,minute_,second_},raw);
}
void VacationDateTime::control(const datetime::DateTimeCall &c) {
  if(!parent_->vacation_editable()) {parent_->user_message("Vacation: Another operation is in progress.");return;}
  FatDateTime d{c.get_year().value_or(year_),c.get_month().value_or(month_),c.get_day().value_or(day_),
      c.get_hour().value_or(hour_),c.get_minute().value_or(minute_),0};
  uint32_t raw;time_t epoch;
  if(!encode_fat_datetime(d,raw) || !vacation_local_time(raw,epoch)) {
    parent_->user_message("Vacation: Invalid or ambiguous local date.");return;
  }
  dirty_=false;observed(raw);dirty_=true;
  parent_->user_message("Vacation dates prepared. Press Program vacation to send both dates.");
}
void AldesUSB::request_vacation_program() {
  PendingSetting setting;setting.kind=CommandKind::VACATION_SET;
  if (!vacation_departure_draft_ || !vacation_return_draft_ ||
      !vacation_departure_draft_->prepared(setting.departure) || !vacation_return_draft_->prepared(setting.return_date)) {
    user_message("Vacation: Not sent. Check both dates, future departure and connection.");return;
  }
  enqueue_setting_(setting);
}
bool AldesUSB::writes_available_(uint32_t now) const {
  return persistence_ok_ && !shutting_down_ &&
      !restart_waiting_ && usb::mounted() &&
      usb::idle() && !usb::pending_events() &&
      usb::generation() == transport_generation_ && session_.write_ready(now) &&
      !session_.pending() && !ack_active_ && !manual_tx_pending_ &&
      (!acquisition_phase_ || user_can_interrupt_acquisition_(now));
}
bool AldesUSB::submit_setting_(const PendingSetting &setting) {
  Command command;command.kind=setting.kind;command.zone=setting.zone;
  const char *reason = build_setting_(setting, command);
  if (reason) {command_message_(command, reason);return true;}
  if (matches(command, session_.report)) {command_message_(command,"Already at this setting. No change needed.");return true;}
  log_frame_("Settings TX",command.frame.bytes.data(),command.frame.size);
  const uint32_t now = now_ms();
  if (now - setting.received_at >= SETTING_WAIT_MS || !settings_wait_allowed_(now) || !writes_available_(now)) return false;
  // Logging may block. Repeat time-dependent validation and all admission guards
  // before beginning, including vacation dates and unprocessed USB evidence.
  reason = build_setting_(setting, command);
  if (reason) {command_message_(command, reason);return true;}
  if (!session_.begin(command, now)) return false;
  if (++active_setting_id_ == 0) ++active_setting_id_;
  for (auto &waiting : pending_settings_) if (waiting.active) waiting.predecessor_id = active_setting_id_;
  if (!usb::submit(command.frame.bytes.data(), command.frame.size)) {
    // A definite refusal has not reached deferred USB submission. No retry.
    session_.delivered(false, now); session_.reject();
    cancel_pending_settings_("Cancelled. USB submission failed.");
    command_message_(command, "Not sent. Check the connection and try again.");
  } else {
    if(command.kind==CommandKind::SETPOINT && command.zone==0) return_watch_active_=false;
    command_message_(command, "Request accepted. Waiting for delivery.");
    control_display_.begin(command);
    if (control_display_.active) { publish_(now); last_publish_ = now; }
  }
  ESP_LOGI(TAG, "Settings request kind=%u zone=%u value=%u: %s", unsigned(command.kind), command.zone + 1, command.value,
           command_status_name(session_.status));
  publish_diagnostics_(now);
  return true; // Consumed even after definite refusal. Never replay a submission.
}

void AldesUSB::publish_timestamp_(ObservedTextSensor *sensor, uint32_t raw) {
  if (sensor == nullptr) return;
  FatDateTime date{};
  if (time_source_ == nullptr || !time_source_->now().is_valid() || !decode_fat_datetime(raw, date)) { sensor->invalidate(); return; }
  ESPTime local{};
  local.year = date.year; local.month = date.month; local.day_of_month = date.day;
  local.hour = date.hour; local.minute = date.minute; local.second = date.second;
  local.recalc_timestamp_local();
  auto roundtrip = ESPTime::from_epoch_local(local.timestamp);
  if (roundtrip.year != date.year || roundtrip.month != date.month || roundtrip.day_of_month != date.day ||
      roundtrip.hour != date.hour || roundtrip.minute != date.minute || roundtrip.second != date.second) {
    sensor->invalidate(); return;
  }
  auto utc = ESPTime::from_epoch_utc(local.timestamp);
  char value[32]{};
  utc.strftime(value, sizeof(value), "%Y-%m-%dT%H:%M:%SZ");
  publish_changed(sensor, std::string(value));
}
void AldesUSB::publish_(uint32_t now) {
  for(unsigned i=0;i<4;i++) publish_changed(effective_limit_sensors_[i],setpoint_limits_[i]);
  publish_changed(limits_source_sensor_,std::string(limits_source_));
  if(suspension_message_ && !return_journal_.phase && session_.write_ready(now)) {
    user_message("Normal operation restored. Acquisition remains stopped.");suspension_message_=false;
  }
  const uint32_t publication = ++control_display_.publication;
  const bool available = session_.available(now);
  const Report21 *r = available ? &session_.report : nullptr;
  published_retained_controls_ = retain_energy_controls_(now);
  const Report21 *controls = (available || published_retained_controls_) ? &session_.report : nullptr;
  // Display-only snapshot for all P21 telemetry; never renew report_at or use
  // retained values for admission, confirmation, remembered targets or drafts.
  const Report21 *telemetry = controls;
  // Projection only. Never feed this report to admission, confirmation or memory.
  const uint8_t refresh = control_display_.refresh;
  control_display_.refresh = 0; // Preserve changes made by publication callbacks.
  uint8_t projected = 0;
  Report21 display = session_.report;
  if (control_display_.active || refresh) {
    if (!available) {
      display.setpoints = control_display_.setpoints;
      display.air = control_display_.air; display.ecs = control_display_.ecs;
    }
    if (control_display_.active) {
      control_display_.apply(display, available, session_.pending());
      projected |= uint8_t(1U << setting_slot_(control_display_.kind, control_display_.zone));
    }
  }
  for (size_t i = 0; i < 8; i++) {
    const auto &setting = pending_settings_[i];
    if (!setting.active || now - setting.received_at >= SETTING_WAIT_MS) continue;
    Command command;
    if (build_setting_(setting, command, true)) continue;
    if (i < 6) display.setpoints[i] = command.value;
    else if (i == 6) display.air = uint8_t(command.value);
    else display.ecs = uint8_t(command.value);
    projected |= uint8_t(1U << i);
  }
  const uint8_t fields = refresh | projected;
  published_available_ = available;
  for (size_t i = 0; i < 6; i++) {
    auto &z = zones_[i];
    float temperature = z.temperature != nullptr
        ? (z.temperature->has_state() ? z.temperature->state : NAN)
        : (controls != nullptr && controls->candidate_valid[i] ? controls->candidates[i] / 100.0f : NAN);
    if (z.climate != nullptr) z.climate->observed((fields & uint8_t((1U << i) | (1U << 6))) ? &display : controls, temperature);
    if (publication != control_display_.publication) return;
    if (z.report_temperature != nullptr) {
      if (telemetry != nullptr && telemetry->candidate_valid[i]) publish_changed(z.report_temperature, telemetry->candidates[i] / 100.0f);
      else z.report_temperature->invalidate();
    }
    if (publication != control_display_.publication) return;
  }
  const Report21 *air_report = fields & (1U << 6) ? &display : controls;
  const Report21 *ecs_report = fields & (1U << 7) ? &display : controls;
  if (air_ != nullptr) { if (air_report != nullptr && air_report->air <= 8) air_->observed(size_t(air_report->air)); else air_->invalidate(); }
  if (publication != control_display_.publication) return;
  if (ecs_ != nullptr) { if (ecs_report != nullptr && ecs_report->ecs <= 2) ecs_->observed(size_t(ecs_report->ecs)); else ecs_->invalidate(); }
  if (publication != control_display_.publication) return;
  if (ecs_level_ != nullptr) {
    if (telemetry != nullptr && telemetry->ecs_level <= 100) publish_changed(ecs_level_, float(telemetry->ecs_level));
    else ecs_level_->invalidate();
  }
  for (size_t i = 0; i < unknown_words_.size(); i++) {
    if (unknown_words_[i] == nullptr) continue;
    if (telemetry != nullptr) publish_changed(unknown_words_[i], float(telemetry->unknown_words[i]));
    else unknown_words_[i]->invalidate();
  }
  for(auto &raw : raw_sensors_) if(raw.sensor && raw.page==0x21) {
    if(telemetry) publish_changed(raw.sensor,float(raw.value));
    else raw.sensor->invalidate();
  }
  if (heating_setback_ != nullptr) {
    if (telemetry != nullptr) publish_changed(heating_setback_, telemetry->heating_setback / 100.0f);
    else heating_setback_->invalidate();
  }
  if (unknown_83_ != nullptr) {
    if (telemetry != nullptr) publish_changed(unknown_83_, float(telemetry->unknown_83));
    else unknown_83_->invalidate();
  }
  if (unknown_86_ != nullptr) {
    if (telemetry != nullptr) publish_changed(unknown_86_, float(telemetry->unknown_86));
    else unknown_86_->invalidate();
  }
  publish_timestamp_(pac_clock_, telemetry != nullptr ? telemetry->clock : 0);
  if(r) {publish_timestamp_(vacation_departure_,r->departure);publish_timestamp_(vacation_return_,r->return_date);}
  if(r) {if(vacation_departure_draft_) vacation_departure_draft_->observed(r->departure);if(vacation_return_draft_) vacation_return_draft_->observed(r->return_date);}
  // The last real value is published once on termination, then normal freshness
  // rules resume. Retained observations do not make the protocol available.
  if (!session_.pending()) control_display_.active = false;
}
void AldesUSB::publish_diagnostics_(uint32_t now) {
  const auto stats = usb::stats();
  const float values[] = {float(stats.rx_packets), float(framer_.valid),
      float(stats.rx_errors + stats.rearm_errors), float(stats.overflows), float(stats.trace_drops),
      float(stats.bus_resets), last_valid_ ? (now-last_valid_at_)/1000.0f : NAN,
      float(framer_.resynchronized_frames), float(framer_.invalid + framer_.truncated - framer_.resynchronized_frames)};
  const bool publish_ages = !ages_published_ || now - last_age_publish_ >= 10000;
  for (size_t i = 0; i < diagnostic_sensors_.size(); i++) {
    if ((i == 6) && !publish_ages) continue;
    if (diagnostic_sensors_[i] != nullptr) publish_changed(diagnostic_sensors_[i], values[i]);
  }
  if (publish_ages) { ages_published_ = true; last_age_publish_ = now; }
  const bool data = usb::mounted() && last_valid_ && now-last_valid_at_<=(session_.active_page==0x20 ? 100000U : protocol::FRESH_MS);
  const bool writable = writes_available_(now);
  published_writable_ = writable;
  const bool flags[] = {usb::mounted(), data, writable};
  for (size_t i = 0; i < diagnostic_binary_.size(); i++) if (diagnostic_binary_[i] != nullptr) publish_changed(diagnostic_binary_[i], flags[i]);
  const char *status = !persistence_ok_ ? "persistence_error_tx_disabled" :
      restart_waiting_ && usb_restarts_ >= 3 ? "usb_restart_budget_exhausted" : restart_waiting_ ? "usb_off_restart_pending" :
      !usb::mounted() ? "usb_not_mounted" :
      acquisition_suspended_ && !writable && session_.active_page == 0x21 ? "acquisition_suspended" :
      return_journal_.phase ? "restoring_setpoint" :
      writable ? "ready" : session_.pending() ? command_status_name(session_.status) :
      (ack_active_ || manual_tx_pending_ || acquisition_phase_) ? "protocol_transaction" :
      manual_hold_ ? "manual_control" :
      session_.active_page != 0x21 ? recovery_status_(now) :
      session_.ready(now) ? "writes_unavailable" :
      session_.available(now) ? "waiting_three_reports" : "waiting_report21";
  if (diagnostic_text_[0] != nullptr) publish_changed(diagnostic_text_[0], std::string(status));
  if (diagnostic_text_[1] != nullptr) {
    char page[8]; std::snprintf(page, sizeof(page), "0x%02X", session_.active_page);
    publish_changed(diagnostic_text_[1], std::string(session_.active_page ? page : "none"));
  }
  if (diagnostic_text_[2] != nullptr) publish_changed(diagnostic_text_[2], std::string(command_status_name(session_.status)));
  publish_recovery_diagnostic_(recovery_status_(now));
}
}  // namespace esphome::aldes_usb

#endif  // USE_ALDES_USB_APPLICATION_TX
