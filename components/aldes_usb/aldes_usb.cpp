// SPDX-License-Identifier: Apache-2.0
#include "esphome/core/defines.h"
#ifdef USE_ALDES_USB_APPLICATION_TX
#include "aldes_usb.h"
#include "vacation_time.h"
#include <ctime>
#include "secondary.h"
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
// One monotonic clock for consumed bytes and application deadlines.
static uint32_t now_ms() { return uint32_t(esp_timer_get_time() / 1000); }

static bool same_float(float a, float b) { return a == b || (std::isnan(a) && std::isnan(b)); }
void AldesUSB::user_message(const std::string &message) {
  startup_message_ = false;
  if (defer_presentation_) { deferred_message_=message; return; }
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
  else if (tx_halted_) command_message_(command, "Not sent. Transmission uncertain; restart the gateway.");
  else if (!link_available_) command_message_(command, "Not sent. Check the connection and try again.");
  else command_message_(command, "Not sent. Waiting for current system data; try again.");
}
void AldesUSB::update_transaction_message_(CommandStatus previous) {
  if (session_.status == previous || session_.command().kind == CommandKind::RECOVERY) return;
  if (session_.status == CommandStatus::UNCONFIRMED || session_.status == CommandStatus::DELIVERY_UNKNOWN)
    cancel_pending_settings_("Cancelled. Previous delivery or application is uncertain; check settings.");
  if(!session_.pending() && (session_.command().kind==CommandKind::VACATION_SET || session_.command().kind==CommandKind::VACATION_CLEAR)) {
    if(defer_presentation_) {
      vacation_presentation_pending_=true;
      if(vacation_departure_draft_) vacation_departure_draft_->discard();
      if(vacation_return_draft_) vacation_return_draft_->discard();
    }
    else {
      if(vacation_departure_draft_) {vacation_departure_draft_->discard();vacation_departure_draft_->observed(session_.report.departure);}
      if(vacation_return_draft_) {vacation_return_draft_->discard();vacation_return_draft_->observed(session_.report.return_date);}
    }
  }
  if(session_.status==CommandStatus::CONFIRMED && session_.command().kind==CommandKind::VACATION_SET) {
    const auto &b=session_.command().baseline;
    if(b.setpoints!=session_.report.setpoints || b.air!=session_.report.air || b.ecs!=session_.report.ecs)
      ESP_LOGW(TAG,"Vacation dates confirmed; other settings differ from submission snapshot; check PAC and external changes");
  }
  if (session_.status == CommandStatus::CONFIRMED) command_message_(session_.command(), "Change confirmed.");
  else if (session_.status == CommandStatus::UNCONFIRMED) command_message_(session_.command(), "Requested but not confirmed. Check settings before retrying.");
  else if (session_.status == CommandStatus::DELIVERY_UNKNOWN) command_message_(session_.command(),
      tx_halted_ ? "Transmission uncertain. Check settings and restart the gateway." : "Delivery uncertain. Check settings before retrying.");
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
    if (report.setpoints[i] == 0 || (report.setpoints[i] >= 500 && report.setpoints[i] <= 3500))
      setpoints[i] = report.setpoints[i];
  if (report.air <= 8) air = report.air;
  if (report.ecs <= 2) ecs = report.ecs;
}
void AldesUSB::ControlDisplay::begin(const Command &command) {
  kind = command.kind; zone = command.zone; requested = command.value;
  active = kind == CommandKind::SETPOINT || kind == CommandKind::AIR || kind == CommandKind::ECS;
}
void AldesUSB::ControlDisplay::apply(Report21 &display, bool pending) const {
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
  t.set_visual_current_temperature_step(0.1f);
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
    if (!std::isfinite(temperature) || same_float(current_temperature, temperature)) {
      if (!had_fan) return;
    } else current_temperature = temperature;
    publish_state();
    return;
  }
  if (!std::isfinite(temperature)) temperature = current_temperature;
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
void RecoverySwitch::write_state(bool state) { parent_->set_automatic_recovery(state); publish_state(state); }
void ContinuousMonitoringSwitch::write_state(bool state) { parent_->request_continuous_monitoring(state); }
void AldesUSB::stop_continuous_monitoring_() {
  continuous_monitoring_=false;
  if(continuous_monitoring_switch_) continuous_monitoring_switch_->publish_state(false);
}
void AldesUSB::request_continuous_monitoring(bool enabled) {
  if(!enabled) {
    const bool active=continuous_monitoring_;
    stop_continuous_monitoring_();
    if(active) request_acquisition(0x21);
    return;
  }
  if(continuous_monitoring_) return;
  if(!developer_mode_) {stop_continuous_monitoring_();return;}
  acquisition_suspended_=false;
  continuous_monitoring_=true;
  if(continuous_monitoring_switch_) continuous_monitoring_switch_->publish_state(true);
  service_acquisition_(now_ms());
}
void VacationProgramButton::press_action() { parent_->request_vacation_program(); }
void VacationClearButton::press_action() { parent_->request_vacation_clear(); }
void PongButton::press_action() { parent_->user_message(parent_->request_ack(0x4A) ? "Connection check requested." : "Connection check: Not sent. Wait and try again."); }
void AckButton::press_action() { parent_->user_message(parent_->request_ack(page_) ? "Diagnostic request accepted." : "Diagnostic request: Not sent. Wait and try again."); }
// Application polling runs only after the loop has drained stream bytes.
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
void AldesUSB::observe_limits_(const std::array<float,4> &values) {
  if(!valid_limits_(values)) {ESP_LOGW(TAG,"Invalid report 0x22 temperature limits ignored");return;}
  setpoint_limits_=values;limits_seen_=true;limits_source_="report_22";
  if(defer_presentation_) {limits_pending_=true;return;}
  persist_limits_();
}
void AldesUSB::persist_limits_() {
  const auto &values=setpoint_limits_;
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
bool AldesUSB::request_acquisition(uint8_t page) { return request_acquisition_(page,false); }
bool AldesUSB::request_acquisition_(uint8_t page,bool immediate) {
  const uint32_t now=now_ms();
  if(page==0x21) {
    stop_continuous_monitoring_();
    if(return_journal_.phase) {user_message("Return transaction in progress. Waiting for confirmation.");return true;}
    if(acquisition_phase_==WAIT_STABLE) {finish_acquisition_(now);user_message("Queued acquisition cancelled. Normal operation active.");return true;}
    if(return_wait_report_) return true;
    if(acquisition_phase_==TECHNICAL || acquisition_phase_==MONITORING) {
      acquisition_phase_=TECHNICAL;acquisition_started_=now;stop_monitoring_=true;
      return_wait_report_=session_.active_page==0x24;
      user_message("Return to normal operation requested.");return true;
    }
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
  if(tx_halted_) return refused("transmissions halted; restart required");
  if(!(link_available_ && !tx_halted_)) return refused("Transport is not connected");
  if(tx_pending_) return refused("TX buffers pending");
  if(unread_()) return refused("stream bytes are awaiting processing");
  if(!resuming && !session_.available(now)) return refused("PAC report 0x21 is not ready or stabilized");
  const char *reason=nullptr;
  if(!return_target_(current,target,&reason)) return refused(reason);
  if(!resuming) {
    if(!last_valid_ || session_.active_page==0 || now-last_valid_at_>(session_.active_page==0x20 ? 100000U : protocol::FRESH_MS))
      return refused("no recent valid PAC report for the control request");
    if(!link_available_) return refused("connection changed; waiting for synchronization");
  }
  acquisition_suspended_=false;requested_page_=page;requested_seen_=false;stop_monitoring_=resuming;acquisition_response_seen_=false;
  if(!resuming && !immediate && !session_.ready(now)) {
    acquisition_phase_=WAIT_STABLE;acquisition_started_=now;acquisition_controls_=0;queued_link_epoch_=link_epoch_;
    user_message("Acquisition queued. Waiting for report 0x21 to stabilize.");
    return true;
  }
  if(!resuming && !request_ack(0x21,AckOrigin::CONTROLLER)) {requested_page_=0;return refused("control request could not be submitted; check connection and retry");}
  acquisition_phase_=TECHNICAL;acquisition_started_=now;acquisition_controls_=resuming?0:1;
  technical24_seen_=resuming;technical24_at_=resuming?now-20000:now;
  return_wait_report_=resuming;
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
  // A failed bounded acquisition must not start a fresh retry budget each loop.
  // Successful P24 sessions can repeat without a quota.
  if(continuous_monitoring_ && requested_page_==0x24 && !requested_seen_ && !suspended) {
    suspended=true;return_failure_="technical acquisition incomplete";
  }
  return_stable_valid_=false;
  acquisition_phase_=ACQ_IDLE; acquisition_finished_=now;acquisition_finished_valid_=true;
  acquisition_suspended_=suspended; technical24_seen_=false;
  // Acquisition ownership ends here; a deliberate developer hold is independent.
  if(suspended) {suspension_message_=true;user_message(std::string("Acquisition suspended: ")+return_failure_+". Check active report and K1.");}
  else if(requested_page_) user_message(requested_seen_ ? "Acquisition complete. Normal operation restored." : "Partial acquisition. Normal operation restored; requested report not received.");
  else if(suspension_message_) user_message("Normal operation restored. Acquisition stopped.");
  if(!suspended) suspension_message_=false;
  requested_page_=0;stop_monitoring_=false;acquisition_response_seen_=false;return_wait_report_=false;
}
bool AldesUSB::user_can_interrupt_acquisition_(uint32_t now) const {
  return (acquisition_phase_==WAIT_STABLE || (acquisition_phase_==TECHNICAL && requested_page_ && !requested_seen_)) &&
     !return_journal_.phase && session_.available(now) && !session_.pending() && !ack_active_ && !manual_tx_pending_ && !tx_pending_;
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
  if(tx_pending_ || unread_()) {return_deferred_=true;return_failure_="stream bytes pending";return false;}
  auto refused=[&](const char *reason){return_failure_=reason;return false;};
  if(!persistence_ok_) return refused("persistent storage unavailable");
  if(session_.pending()) return refused("settings transaction pending");
  if(!link_available_ || tx_halted_) return refused("connection unavailable");
  if(!setpoint_command(0,value/100.0f,command,setpoint_limits_[i],setpoint_limits_[i+1])) return refused("target outside effective temperature limits");
  if(restore) {
    if(!session_.write_ready(now) || session_.report.air!=mode || session_.report.setpoints[0]!=return_journal_.temporary) return false;
    return_journal_.phase=2;
    if(!save_return_()) return refused("return journal commit failed");
    // NVS may block: recheck clock, unread bytes and link before admission.
    now=now_ms();
    if(tx_pending_ || unread_()) {return_deferred_=true;return_failure_="stream bytes arrived during journal commit";return false;}
    if(!link_available_ || tx_halted_) return refused("Connection changed during restore journal commit");
    if(!session_.begin(command,now)) return refused("restore session admission refused");
  } else {
    uint16_t current=0,target=0;
    if(!session_.report24_k1(now,current) || !return_target_(current,target) || target!=value) return false;
    return_journal_.original=current;return_journal_.temporary=value;return_journal_.phase=1;return_journal_.mode=session_.report.air;
    if(!save_return_()) return refused("return journal commit failed");
    now=now_ms();
    if(tx_pending_ || unread_()) {return_deferred_=true;return_failure_="stream bytes arrived during journal commit";return false;}
    if(!link_available_ || tx_halted_) return refused("Connection changed during nudge journal commit");
    if(!session_.report24_k1(now,current) || current!=return_journal_.original) return refused("fresh report 0x24 K1 evidence changed during commit");
    if(!session_.begin_k1_variation(command,now,setpoint_limits_[i],setpoint_limits_[i+1])) return refused("nudge session admission refused");
  }
  if(!request_tx_(command.frame.bytes.data(),command.frame.size)) {session_.tx_drained(false,now);return refused("TX request refused");}
  acquisition_phase_=restore?RESTORE_PENDING:NUDGE_PENDING;
  return_stable_valid_=false;
  return_watch_active_=false;
  ESP_LOGW(TAG,"Automatic return K1=%u, restoring=%u; awaiting delivery and report 0x21",unsigned(value),restore);
  return true;
}
void AldesUSB::service_acquisition_(uint32_t now) {
  const bool idle=(link_available_ && !tx_halted_) && !tx_pending_ && !unread_() && persistence_ok_ &&
      !session_.pending() && !ack_active_ && !manual_tx_pending_;
  // Reconciliation owns the component even when automatic polling is disabled.
  if(return_journal_.phase && !acquisition_phase_) acquisition_phase_=RECONCILE;
  if(acquisition_phase_>=NUDGE_PENDING) {
    if(session_.pending()) return;
    if(!session_.available(now)) {
      return_stable_valid_=false;
      if(now-acquisition_started_>300000) {acquisition_suspended_=true;user_message("K1 restoration unresolved. Waiting for fresh report 0x21; check K1.");}
      return;
    }
    const auto current=session_.report.setpoints[0];
    if(current==return_journal_.original || current!=return_journal_.temporary) {
      // Never overwrite a different externally observed target.
      if(!idle) return;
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
    // Transport occupancy delays emission, not stability of valid observations.
    if(!idle || !session_.write_ready(now)) return;
    if(!submit_return_(return_journal_.original,true,now) && !return_deferred_) {acquisition_suspended_=true;user_message(std::string("Restoration refused: ")+return_failure_);}
    return;
  }
  if(acquisition_phase_==MONITORING) {
    if(session_.active_page==0x21 && session_.available(now)) {
      finish_acquisition_(now);
    } else if(!(link_available_ && !tx_halted_) || !last_valid_ || !report_seen_[3] || now-report_seen_at_[3]>60000) {
      return_failure_="technical report stale or transport unavailable";finish_acquisition_(now,true);
    } else if(session_.active_page!=0x24) {
      return_failure_="technical monitoring interrupted by another report";finish_acquisition_(now,true);
    }
    if(acquisition_phase_ || !continuous_monitoring_) return;
  }
  if(acquisition_phase_ && !session_.pending() && !manual_tx_pending_ &&
     (!(link_available_ && !tx_halted_) || now-acquisition_started_>=(stop_monitoring_ ? 90000U : 540000U))) {
    finish_acquisition_(now,true);return;
  }
  if(acquisition_phase_) {
    if(acquisition_phase_==WAIT_STABLE) {
      if(now-acquisition_started_>=360000) {finish_acquisition_(now);return;}
      if(link_epoch_!=queued_link_epoch_) {finish_acquisition_(now,true);return;}
      if(!session_.available(now)) {finish_acquisition_(now,true);return;}
      uint16_t target=0;
      if(!return_target_(session_.report.setpoints[0],target)) {finish_acquisition_(now);return;}
      if(!idle || !session_.ready(now)) return;
      if(request_ack(0x21,AckOrigin::CONTROLLER)) {
        acquisition_phase_=TECHNICAL;acquisition_controls_=1;
        user_message("Acquisition started. User commands temporarily unavailable.");
      } else {finish_acquisition_(now,true);}
      return;
    }
    if(return_wait_report_) return;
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
      if(!(continuous_monitoring_ && requested_page_==0x24) && !session_.ready(now)) return;
      if(request_ack(0x21,AckOrigin::CONTROLLER)) {
        acquisition_controls_++;acquisition_response_seen_=false;
        user_message(continuous_monitoring_ ? "Requested report not received. Retrying technical monitoring." : "Requested report not received. Retrying after normal operation stabilized.");
      }
      return;
    }
    if(acquisition_phase_<=ENERGY_RETURN) {
      if(session_.active_page==0x26 && acquisition_phase_==ENERGY_REQUESTED) {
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
    if(now-last_valid_at_>1500) return;
    const uint8_t page=session_.active_page;
    if(page==0x20 || page==0x22 || page==0x23) {
      const unsigned index=page==0x20?0:page==0x22?1:2;
      if(!report_seen_[index] || report_seen_at_[index]!=last_valid_at_) {finish_acquisition_(now,true);return;}
      if(request_ack(page,AckOrigin::CONTROLLER)) acquisition_controls_++;
    } else finish_acquisition_(now,true);
    return;
  }
  if(continuous_monitoring_) {
    // First valid P21 suffices; no normal stabilization or inter-acquisition
    // delay. Transient admission refusals retain the opt-in. The existing
    // bounded acquisition owns retries; suspension requires explicit reactivation.
    if(idle && developer_mode_ && !acquisition_suspended_ && !shutting_down_ && !return_journal_.phase &&
       !has_pending_settings_() && !manual_hold_ && session_.available(now))
      request_acquisition_(0x24,true);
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
  stop_continuous_monitoring_(); // Volatile opt-in; never restored after reboot.
  for (auto &zone : zones_) if (zone.enabled && zone.climate) zone.climate->init_memory();
  persistence_ok_ = load_return_();
  if(!load_limits_()) ESP_LOGW(TAG,"Limits cache unavailable; fallback limits used");
  if (return_journal_.phase) acquisition_phase_=RECONCILE;
  if (!persistence_ok_) { session_.set_options(false, false); user_message("Storage error. Writes are disabled; check the gateway."); ESP_LOGE(TAG, "Return journal unavailable; all transmissions disabled"); }
  framer_.set_callback(frame_callback_, this);
  framer_.set_rejected_callback(rejected_callback_);
  publish_(now_ms()); publish_diagnostics_(now_ms());
}
void AldesUSB::on_shutdown() {
  stop_continuous_monitoring_();
  cancel_pending_settings_("Cancelled. Gateway is shutting down.");
  shutting_down_ = true; return_stable_valid_=false; session_.transport_fault(); last_valid_=false;
  if (control_display_.active || control_display_.refresh) publish_(now_ms());
}
void AldesUSB::dump_config() {
  ESP_LOGCONFIG(TAG, "Aldes T.One over UARTComponent");
  ESP_LOGCONFIG(TAG, "  Developer: %s; bounded recovery: %s", YESNO(developer_mode_), YESNO(automatic_recovery_));
  ESP_LOGCONFIG(TAG, "  Zone temperatures use the PAC report unless an external sensor is configured");
  ESP_LOGCONFIG(TAG, "  Raw frame logging: %s", YESNO(detailed_logging_()));
}
bool AldesUSB::request_ack(uint8_t page, AckOrigin origin) {
  const bool controlled=origin==AckOrigin::CONTROLLER;
  const uint32_t now=now_ms();
  const bool pong_cooldown=page==0x4A && ack_used_ && now-ack_last_<5000;
  const uint32_t freshness=session_.active_page==0x20 ? 100000U : protocol::FRESH_MS;
  const bool k1_recovery=k1_recovery_allowed_() && page==session_.active_page;
  if ((((acquisition_phase_ && !k1_recovery) || has_pending_settings_()) && !controlled) || ((page<0x20 || page>0x28) && page!=0x4A) ||
      (page==0x4A && (!ping_valid_ || session_.active_page!=0x4A)) || (!developer_mode_ && !controlled) ||
      !persistence_ok_ || shutting_down_ || tx_halted_ || ack_active_ || manual_tx_pending_ || session_.pending() || !last_valid_ || session_.active_page==0 ||
      now-last_valid_at_>freshness || tx_pending_ || unread_() ||
      !link_available_ || pong_cooldown) {
    if (page==0x4A && !ping_valid_) ESP_LOGW(TAG,"Pong refused: active frame is not the exact valid Ping");
    ESP_LOGW(TAG,"ACK 0x%02X refused: unavailable, busy or cooldown active",page);
    if (developer_mode_) {
      ESP_LOGD(TAG,"ACK guards developer=%u persistence=%u shutdown=%u restart=%u "
                   "active_tx=%u pending=%u session_pending=%u active_page=0x%02X fresh=%u "
                   "tx_idle=%u rx_pending=%u link=%u cooldown=%u",
               developer_mode_,persistence_ok_,shutting_down_,tx_halted_,
               ack_active_,manual_tx_pending_,session_.pending(),session_.active_page,
               last_valid_ && now-last_valid_at_<=freshness,!tx_pending_,unread_(),
               link_available_,pong_cooldown);
    }
    return false;
  }
  uint8_t command[]={0xFD,0xFA,0x08,0xFF,uint8_t(page+0x20),page,0xFE,0};
  const size_t command_size=page==0x4A ? 7 : 8;
  if (page==0x4A) {
    const uint8_t pong[]={0xFD,0xFA,0x07,0xFF,0x13,0xFE,0xF2};
    std::copy(pong,pong+7,command);
  } else protocol::seal(command,8);
  ack_active_=true; ack_drained_=false; ack_page_=page; ack_at_=now; ack_last_=now; ack_used_=true;
  if(controlled && acquisition_phase_==TECHNICAL && requested_page_) acquisition_response_seen_=false;
  if (!controlled) manual_hold_=true;
  manual_tx_pending_=true; manual_tx_at_=now;
  if (!request_tx_(command,command_size)) {
    manual_tx_pending_=false; ack_active_=false; ESP_LOGE(TAG,"ACK submission failed; no retry"); return false;
  }
  // UART request time, not the timestamp of a preparatory log or USB delivery.
  ack_at_=ack_last_=manual_tx_at_=tx_requested_at_;
  if (developer_mode_) {
    ESP_LOGD(TAG,"%s 0x%02X submitted from report 0x%02X; requested_at=%lu ms rx_to_request=%lu ms",
             page==0x4A?"Pong":"ACK",page==0x4A?0x13:page,session_.active_page,
             (unsigned long)tx_requested_at_,(unsigned long)(tx_requested_at_-last_valid_at_));
  }
  log_frame_("Control TX",command,command_size);
  return true;
}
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
  FramePresentation event{};event.frame.size=std::min(size,event.frame.bytes.size());
  std::copy_n(data,event.frame.size,event.frame.bytes.begin());event.rejection=reason;
  event.at=self->framer_.last_byte_at();
  self->queue_frame_presentation_(event);
}
void AldesUSB::frame_callback_(void *context, const Frame &frame) {
  auto *self = static_cast<AldesUSB *>(context);
  self->frame_at_ = self->framer_.last_byte_at();
  self->on_frame_(frame);
}
void AldesUSB::observe_raw_sensors_(const Frame &frame) {
  // Only called after the model's existing decoder has accepted this layout.
  for(auto &raw : raw_sensors_) {
    if(!raw.sensor || raw.page!=frame.opcode()) continue;
    const auto value=raw.width==1 ? frame.bytes[raw.offset] : le16(frame.bytes.data()+raw.offset);
    publish_changed(raw.sensor,float(value));
  }
}
void AldesUSB::on_frame_(const Frame &frame) {
  protocol::Secondary secondary;
  const bool secondary_valid=protocol::decode_secondary(frame,model_aqua_,secondary);
  if(secondary_valid) {
    const uint8_t pages[]={0x20,0x22,0x23,0x24,0x26};
    for(unsigned i=0;i<5;i++) if(frame.opcode()==pages[i]) {report_seen_[i]=true;report_seen_at_[i]=frame_at_;}
    if(acquisition_phase_==TECHNICAL && frame.opcode()==0x24 && !technical24_seen_) {technical24_seen_=true;technical24_at_=frame_at_;}
    if(acquisition_phase_==TECHNICAL && requested_page_==0x24 && frame.opcode()==0x24 && !stop_monitoring_) acquisition_phase_=MONITORING;
    if(requested_page_==frame.opcode()) {requested_seen_=true;user_message(requested_page_==0x24?"Technical monitoring active. Use Report: Switch to normal monitoring (0x21) to exit.":"Requested report received. Returning to normal operation.");}
    if(secondary.page==0x22) {std::array<float,4> limits;for(unsigned i=0;i<4;i++)limits[i]=float(secondary.values[i]);observe_limits_(limits);}
  }
  protocol::Schedule23 schedule;
  const bool schedule_valid=protocol::decode23(frame,schedule);
  if(schedule_valid) {report_seen_[2]=true;report_seen_at_[2]=frame_at_;if(requested_page_==0x23) {requested_seen_=true;user_message("Requested report received. Returning to normal operation.");}}
  FramePresentation presentation{frame,frame_at_,0};
  presentation.suppress_technical=stop_monitoring_ || return_journal_.phase;
  Report21 checked{};
  if (frame.opcode() == 0x21 && !decode21(frame, checked))
    rejected_callback_(this, frame.bytes.data(), frame.size, "invalid report 0x21 length or signature");
  static const uint8_t ping[]={0xFA,0xFD,0x07,0xFF,0x4A,0xFE,0xBB};
  ping_valid_ = frame.size == sizeof(ping) && std::memcmp(frame.bytes.data(),ping,sizeof(ping)) == 0;
  last_valid_ = frame.opcode() != 0x21 || decode21(frame, checked);
  if (last_valid_) last_valid_at_ = frame_at_;
  // Wait for newly received, decoded report evidence, never a prefix or rejected
  // frame. Existing navigation/return guards decide what to do with that report.
  if(return_wait_report_ && (secondary_valid || schedule_valid || (frame.opcode()==0x21 && last_valid_)) &&
     uint32_t(frame_at_-acquisition_started_) < 0x80000000U)
    return_wait_report_=false;
  // Expiry can rescue a report whose bytes were consumed before the local TX drain.
  // Compare in unsigned time so reports at the drain timestamp and clock wrap work.
  if (ack_active_ && ack_drained_ && last_valid_ && uint32_t(frame_at_-ack_drained_at_) < 0x80000000U) {
    if(acquisition_phase_==TECHNICAL && requested_page_) acquisition_response_seen_=true;
    ack_rx_page_=frame.opcode(); ack_active_=false;
    presentation.ack_page=ack_page_;
    presentation.ack_at=ack_at_;
  }
  if (recovery_observation_pending_ && last_valid_ && uint32_t(frame_at_-recovery_drained_at_) < 0x80000000U) {
    presentation.recovery_page=recovery_observed_page_;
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

  presentation.settings_confirmed=before_status!=session_.status && session_.status==protocol::CommandStatus::CONFIRMED;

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

  presentation.reports=session_.report_sequence;
  queue_frame_presentation_(presentation);
}
void AldesUSB::queue_frame_presentation_(FramePresentation event) {
  // Bounded presentation batch. Under excessive input, fall back to the old
  // synchronous publication behavior, preserving every trace and observation.
  if(frame_presentations_.size()==64) present_frames_();
  frame_presentations_.push_back(std::move(event));
}
void AldesUSB::present_frames_() {
  for(size_t i=0;i<frame_presentations_.size();i++) {
    const auto event=frame_presentations_[i];
    present_frame_(event);
  }
  frame_presentations_.clear();
}
void AldesUSB::present_frame_(const FramePresentation &event) {
  const auto &frame=event.frame;
  if(event.rejection) {
    ESP_LOGD(TAG,"Rejected RX: %s; captured=%u; consumed_at=%lu ms",event.rejection,unsigned(frame.size),(unsigned long)event.at);
    log_frame_("Rejected RX",frame.bytes.data(),frame.size);return;
  }
  protocol::Secondary secondary;
  if(protocol::decode_secondary(frame,model_aqua_,secondary)) {
    if(secondary.page!=0x24 || !event.suppress_technical) observe_raw_sensors_(frame);
    if(model_aqua_ && dhw_heating_ && secondary.page==0x24 && !event.suppress_technical &&
       now_ms()-event.at<=protocol::FRESH_MS) {
      // All conditions come from this valid report, never retained sensor states.
      const auto *p=frame.bytes.data();
      dhw_heating_valid_=true;dhw_heating_at_=event.at;
      publish_changed(dhw_heating_,le16(p+27)==5 && le16(p+43)>0 &&
                      le16(p+33)==90 && le16(p+35)==90);
    }
    if(secondary.page==0x22) publish_changed(installation_id_,std::to_string(le32(frame.bytes.data()+5)));
    const unsigned base=secondary.page==0x20?0:secondary.page==0x22?2:secondary.page==0x24?6:12;
    for(unsigned i=0;i<secondary.count;i++) {
      if(secondary.page==0x22 && i<4) {
        std::array<float,4> limits;for(unsigned j=0;j<4;j++) limits[j]=float(secondary.values[j]);
        if(!valid_limits_(limits)) continue;
      }
      if(secondary.page==0x24 && event.suppress_technical) continue;
      unsigned index = base+i;
      if(secondary.page==0x22 && i>=4) index=i<6?20+i-4:31+i-6;
      if(secondary.page==0x24) {
        if(model_aqua_) {
          // Decoder values to shared and AquaAIR-specific entity slots.
          static constexpr unsigned indices[]={6,7,8,25,26,11,27,28,23,24,29,30,22,81,82,83,84};
          index=indices[i];
        }
        else if(i==secondary.count-1) index=22; // Shared indoor fan.
        else if(!model_aqua_ && (i==1 || i==2)) index=26+i;
        else if(!model_aqua_ && i>=3) index=23+i-3; // Shared probe entities.
      }
      const double value=secondary.values[i];
      if((secondary.page!=0x24 || value!=-40) && std::isfinite(value)) publish_changed(secondary_sensors_[index],float(value));
    }
  }
  protocol::Schedule23 schedule;
  const bool schedule_valid=protocol::decode23(frame,schedule);
  if(schedule_valid) for(unsigned program=0;program<4;program++) {
    if (program_schedules_[program] != nullptr)
      publish_changed(program_schedules_[program], format_schedule(schedule.days[program], program >= 2));
  }

  Report21 checked;
  if(decode21(frame,checked)) {
    observe_clock_(checked.clock, event.at);
    observe_raw_sensors_(frame);
  }
  if(event.settings_confirmed) ESP_LOGI(TAG,"Settings confirmed by new matching report 0x21 (TX drain alone was not sufficient)");
  if(event.ack_page) ESP_LOGD(TAG,"ACK 0x%02X observed report 0x%02X after %lu ms; consumed_at=%lu ms",event.ack_page,frame.opcode(),(unsigned long)(event.at-event.ack_at),(unsigned long)event.at);
  if(event.recovery_page) ESP_LOGI(TAG,"Recovery ACK 0x%02X: observed report 0x%02X after TX request",event.recovery_page,frame.opcode());
  if(developer_mode_) ESP_LOGD(TAG,"RX page=0x%02X length=%u valid; reports21=%lu; consumed_at=%lu ms",frame.opcode(),frame.size,(unsigned long)event.reports,(unsigned long)event.at);
  log_frame_("RAW RX",frame.bytes.data(),frame.size);
}
void AldesUSB::finish_presentation_() {
  defer_presentation_=false;
  if(!deferred_message_.empty()) {
    const auto message=std::move(deferred_message_);deferred_message_.clear();user_message(message);
  }
  if(deferred_recovery_reason_) {
    const char *reason=deferred_recovery_reason_;deferred_recovery_reason_=nullptr;publish_recovery_diagnostic_(reason);
  }
  present_frames_();
  if(limits_pending_) {limits_pending_=false;persist_limits_();}
  if(vacation_presentation_pending_) {
    vacation_presentation_pending_=false;
    if(vacation_departure_draft_) vacation_departure_draft_->observed(session_.report.departure);
    if(vacation_return_draft_) vacation_return_draft_->observed(session_.report.return_date);
  }
}

bool AldesUSB::request_tx_(const uint8_t *data, size_t size) {
  // Single writer, no unread/partial report, and no replay after submission.
  if (!link_available_ || tx_halted_ || tx_pending_ || unread_() || !size) return false;
  tx_pending_ = true; tx_requested_at_ = now_ms();
  write_array(data, size);  // void: acceptance and physical delivery are unknown.
  return true;
}
void AldesUSB::cancel_transport_(uint32_t now) {
  (void) now;
  cancel_pending_settings_("Cancelled. Connection interrupted.");
  acquisition_response_seen_ = false;
  interrupt_recovery_diagnostic_();
  return_stable_valid_ = false; session_.transport_fault(); last_valid_ = false; framer_.reset();
  tx_halted_ = true; manual_tx_pending_ = false; ack_active_ = false;
  user_message("Transmission uncertain. Check settings and restart the gateway before sending again.");
  ESP_LOGW(TAG, "Application TX halted until restart; pending native bytes cannot be cancelled; no replay");
}
void AldesUSB::service_tx_(uint32_t now) {
  if (!tx_pending_ || tx_halted_) return;
  if (!link_available_ || now - tx_requested_at_ >= protocol::TX_TIMEOUT_MS) { cancel_transport_(now); return; }
  const auto result = flush();
  if (now_ms() - tx_requested_at_ >= protocol::TX_TIMEOUT_MS) { cancel_transport_(now_ms()); return; }
  if (result == uart::UARTFlushResult::UART_FLUSH_RESULT_TIMEOUT) return;
  if (result != uart::UARTFlushResult::UART_FLUSH_RESULT_SUCCESS) { cancel_transport_(now); return; }
  tx_pending_ = false;
  now = now_ms();
  if (manual_tx_pending_) {
    manual_tx_pending_ = false;
    if (ack_active_) { ack_drained_ = true; ack_drained_at_ = now; }
  } else {
    const auto previous = session_.status;
    if (previous == CommandStatus::TX_PENDING && session_.command().kind == CommandKind::RECOVERY) {
      recovery_observed_page_ = uint8_t(session_.command().value); recovery_observation_pending_ = true;
      recovery_drained_at_ = now;
      recovery_delivery_ = "buffers drained; delivery unknown";
      publish_recovery_diagnostic_("awaiting report");
    }
    session_.tx_drained(true, now);
    if (previous == CommandStatus::TX_PENDING && session_.status == CommandStatus::AWAITING_READBACK)
      command_message_(session_.command(), "Requested. Waiting for confirmation.");
  }
}
void AldesUSB::loop() {
  if (shutting_down_) return;
  defer_presentation_=true;
  uint32_t now = now_ms();
  const auto status_at_start = session_.status;
  if (link_changed_) {
    link_changed_ = false;
    cancel_pending_settings_("Cancelled. Connection changed.");
    framer_.reset(); last_valid_ = false; return_stable_valid_ = false;
    interrupt_recovery_diagnostic_(); acquisition_response_seen_ = false;
    if (tx_pending_ || manual_tx_pending_ || ack_active_ || session_.pending()) cancel_transport_(now);
    session_.set_connected(false);
  }
  session_.set_connected(link_available_ && !tx_halted_);
  if (connection_seen_ && !link_available_) {
    recovering_message_ = true; connection_seen_ = false;
    user_message("Connection lost. Check the gateway and cable.");
  } else if (link_available_) connection_seen_ = true;
  // Never service TX from callbacks or run the parser in the native USB task.
  service_tx_(now);
  for (size_t read = 0; read < 4096 && available(); ) {
    uint8_t bytes[64]; const size_t n = std::min(sizeof(bytes), available());
    if (!read_array(bytes, n)) { cancel_transport_(now_ms()); break; }
    read += n; rx_bytes_ += n;
    if (!link_available_ || tx_halted_) continue;
    const uint32_t consumed_at = now_ms();
    const auto failures = framer_.invalid + framer_.truncated;
    const auto interruptions = framer_.resynchronized_frames;
    const auto checksums = framer_.checksum_errors;
    framer_.feed(bytes, n, consumed_at);
    if (framer_.invalid + framer_.truncated - failures != framer_.resynchronized_frames - interruptions) {
      interrupt_recovery_diagnostic_(); acquisition_response_seen_ = false;
      recovering_message_ = true;
      if (!session_.pending()) user_message("Connection problem. Waiting for recovery checks.");
      const bool single_checksum = framer_.checksum_errors - checksums == 1 &&
          framer_.invalid + framer_.truncated - failures == 1;
      return_stable_valid_ = false; session_.application_rx_fault(single_checksum); last_valid_ = false;
      if (!session_.readback_can_restore_writes(now_ms()))
        cancel_pending_settings_("Cancelled. Invalid PAC data; recovery required.");
      if (tx_pending_) { cancel_transport_(now_ms()); break; }
    }
  }
  // Stream consumption can install timestamps newer than the loop-entry snapshot.
  // Never expire or age those records using a pre-drain time.
  now = now_ms();
  const auto before_expiry = framer_.invalid + framer_.truncated;
  const auto before_resync = framer_.resynchronized_frames;
  framer_.expire(now);
  if (framer_.invalid + framer_.truncated - before_expiry != framer_.resynchronized_frames - before_resync) {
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
    manual_tx_pending_ = false; ack_active_=false; ESP_LOGE(TAG, "Manual page-control TX drain timeout; no retry"); cancel_transport_(now);
  }
  if (ack_active_ && now-ack_at_ >= 180000) { ack_active_=false; ESP_LOGW(TAG,"ACK timed out without complete result; no retry"); }
  if (session_.tx_timed_out(now)) { ESP_LOGW(TAG,"TX halt reason: pending TX drain deadline"); cancel_transport_(now); }

  // Finish the old projection in RAM before a successor or recovery takes TX.
  // Publish its observed rollback/readback later, even if recovery owns Session.
  if (control_display_.active && !session_.pending()) {
    if (session_.available(now) && session_.report.air <= 8 && control_display_.kind == CommandKind::SETPOINT &&
        control_display_.zone < zones_.size() && zones_[control_display_.zone].climate != nullptr)
      zones_[control_display_.zone].climate->remember(session_.report.setpoints[control_display_.zone]);
    control_display_.refresh |= uint8_t(1U << setting_slot_(control_display_.kind,control_display_.zone));
    control_display_.active=false;
  }

  service_acquisition_(now);

  service_pending_settings_(now_ms());
  service_recovery_(now_ms());
  finish_presentation_();
  now = now_ms();  // Logging may have blocked since RX processing.
  if(dhw_heating_ && (!link_available_ || tx_halted_ || !last_valid_ || session_.active_page!=0x24 || !dhw_heating_valid_ ||
      now-dhw_heating_at_>protocol::FRESH_MS || stop_monitoring_ || return_journal_.phase)) {
    dhw_heating_valid_=false;
    if(dhw_heating_->has_state()) dhw_heating_->invalidate_state();
  }
  if (control_display_.refresh || now - last_publish_ >= 1000 || session_.available(now) != published_available_) { publish_(now); last_publish_ = now; }
  if (now - last_diagnostics_ >= 1000 || writes_available_(now) != published_writable_) {
    publish_diagnostics_(now); last_diagnostics_ = now;
  }
}
void AldesUSB::interrupt_recovery_diagnostic_() {
  if (std::strcmp(recovery_delivery_, "TX requested") == 0)
    recovery_delivery_="delivery unknown";
  if (recovery_observation_pending_) recovery_observation_interrupted_=true;
  recovery_observation_pending_=false;
}
void AldesUSB::publish_recovery_diagnostic_(const char *reason) {
  if(defer_presentation_) {deferred_recovery_reason_=reason;return;}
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
    std::snprintf(message,sizeof(message),"ACK 0x%02X: %s; next report: %s; wait: %s; retries: %u/10 in 10 min",
                  recovery_diagnostic_page_,recovery_delivery_,next,reason,session_.recovery_retries);
  }
  publish_changed(diagnostic_text_[3],std::string(message));
}
bool AldesUSB::k1_recovery_allowed_() const {
  // Reconciliation needs P21 evidence; let existing navigation recover it without
  // releasing K1 ownership or permitting another settings/return transaction.
  if (!return_journal_.phase || acquisition_phase_<NUDGE_PENDING) return false;
  switch (session_.active_page) {
    case 0x20: case 0x25: case 0x26: case 0x27: case 0x28: return true;
    default: return false;
  }
}
const char *AldesUSB::recovery_status_(uint32_t now) const {
  if (!persistence_ok_) return "persistence_error_tx_disabled";
  if (shutting_down_) return "gateway_shutting_down";
  if (tx_halted_) return "tx_halted_restart_required";
  if (manual_hold_) return "manual_control";
  const bool k1_recovery=k1_recovery_allowed_();
  if (return_journal_.phase && !k1_recovery) return "restoring_setpoint";
  if ((acquisition_phase_ && !k1_recovery) || ack_active_ || manual_tx_pending_) return "protocol_transaction";
  if (!(link_available_ && !tx_halted_)) return "link_unavailable";
  if (tx_pending_) return "recovery_transport_busy";
  if (unread_() || !link_available_) return "recovery_rx_pending";
  return session_.recovery_status(now);
}
void AldesUSB::service_recovery_(uint32_t now) {
  const char *reason = recovery_status_(now);
  if (std::strcmp(reason, recovery_wait_reason_) != 0) {
    if (automatic_recovery_ && session_.active_page != 0x21 && std::strcmp(reason,"recovery_ready")!=0)
      ESP_LOGI(TAG, "Recovery: %s (report 0x%02X, retries %u/10 in 10 min)", reason, session_.active_page, session_.recovery_retries);
    if (recovering_message_ && std::strcmp(reason, "recovery_rate_limited") == 0) {
      recovery_paused_message_ = true;
      user_message("Connection recovery paused. It will retry automatically later.");
    }
    recovery_wait_reason_ = reason;
  }
  if (std::strcmp(reason, "recovery_ready") != 0) {publish_recovery_diagnostic_(reason);return;}
  Command recovery;
  if (!session_.next_recovery(recovery, now)) return;
  // Repeat admission immediately before submission; preparation spends nothing.
  now = now_ms();
  if (std::strcmp(recovery_status_(now), "recovery_ready") != 0 ||
      !session_.recovery_evidence_current(uint8_t(recovery.value), now)) {
    recovery_diagnostic_page_=uint8_t(recovery.value); recovery_next_report_=0;
    recovery_delivery_="cancelled before submission"; recovery_observation_interrupted_=false;
    publish_recovery_diagnostic_(recovery_status_(now));
    ESP_LOGI(TAG, "Recovery ACK 0x%02X cancelled before submission: %s", unsigned(recovery.value), recovery_status_(now));
    return;
  }
  if (!request_tx_(recovery.frame.bytes.data(), recovery.frame.size)) {
    recovery_diagnostic_page_=uint8_t(recovery.value); recovery_next_report_=0;
    recovery_delivery_="not submitted"; recovery_observation_interrupted_=false;
    publish_recovery_diagnostic_("transport refused");
    ESP_LOGI(TAG, "Recovery ACK 0x%02X not submitted: transport refused", unsigned(recovery.value));
    return;
  }
  session_.recovery_submitted(recovery, now);
  recovery_diagnostic_page_=uint8_t(recovery.value); recovery_next_report_=0;
  recovery_delivery_="TX requested"; recovery_observation_interrupted_=false;
  publish_recovery_diagnostic_("awaiting TX drain");
  ESP_LOGI(TAG, "Recovery ACK 0x%02X requested through UART, retries %u/10 in 10 min; requested_at=%lu ms rx_to_request=%lu ms", unsigned(recovery.value), session_.recovery_retries,(unsigned long)tx_requested_at_,(unsigned long)(tx_requested_at_-last_valid_at_));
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
  const bool energy = acquisition_phase_ == ENERGY_REQUESTED || acquisition_phase_ == ENERGY_RETURN;
  const bool setting = session_.pending() && session_.command().kind != CommandKind::RECOVERY;
  if (!persistence_ok_ || shutting_down_ || tx_halted_ || !(link_available_ && !tx_halted_) ||
      !link_available_ || return_journal_.phase ||
      (acquisition_phase_ && !energy) || (!energy && (ack_active_ || manual_tx_pending_)) ||
      (session_.pending() && !setting)) return false;
  // Retain successors through the captured checksum race only while the original
  // ordinary transaction can still restore write aptitude without recovery.
  if (setting && session_.readback_can_restore_writes(now)) return true;
  return last_valid_ && !session_.recovery_stabilizing() && session_.age(now) <= protocol::FRESH_MS &&
      (session_.available(now) || (energy && session_.active_page == 0x26));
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
    const unsigned index = air >= 5 ? 2 : 0;
    uint16_t target = setting.value;
    if (setting.zone_mode) {
      if (zones_[setting.zone].climate == nullptr) return "Not sent. This thermostat is not configured.";
      if (!((setting.value == climate::CLIMATE_MODE_HEAT && air >= 1 && air <= 4) ||
            (setting.value == climate::CLIMATE_MODE_COOL && air >= 5 && air <= 8)))
        return "Not sent. Use Global air mode to select heating or cooling.";
      target = setting.explicit_target ? setting.explicit_target :
          (current ? current : zones_[setting.zone].climate->remembered());
      // Only a deliberate activation may choose a default. Keep confirmed and
      // explicit targets authoritative; remember the fallback only on readback.
      if (!target) {
        const float fallback = air >= 5 ? 26.0f : 19.0f;
        target = uint16_t(std::clamp(fallback, setpoint_limits_[index], setpoint_limits_[index+1]) * 100);
      }
    } else if (current == 0 && air == 0) return "Not sent. Use Global air mode to select heating or cooling.";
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
  if(!decode_fat_datetime(raw,d)) {if(raw!=0 || !has_state()) return;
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
      !tx_halted_ && (link_available_ && !tx_halted_) &&
      !tx_pending_ && !unread_() &&
      link_available_ && session_.write_ready(now) &&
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
  // before beginning, including vacation dates and unprocessed stream bytes.
  reason = build_setting_(setting, command);
  if (reason) {command_message_(command, reason);return true;}
  if (!session_.begin(command, now)) return false;
  if (++active_setting_id_ == 0) ++active_setting_id_;
  for (auto &waiting : pending_settings_) if (waiting.active) waiting.predecessor_id = active_setting_id_;
  if (!request_tx_(command.frame.bytes.data(), command.frame.size)) {
    // Refused locally before write_array(). No retry.
    session_.tx_drained(false, now); session_.reject();
    cancel_pending_settings_("Cancelled. TX request refused.");
    command_message_(command, "Not sent. Check the connection and try again.");
  } else {
    if(command.kind==CommandKind::SETPOINT && command.zone==0) return_watch_active_=false;
    command_message_(command, "Requested. Waiting for confirmation.");
    control_display_.begin(command);
    if (control_display_.active) { publish_(now); last_publish_ = now; }
  }
  ESP_LOGI(TAG, "Settings request kind=%u zone=%u value=%u: %s", unsigned(command.kind), command.zone + 1, command.value,
           command_status_name(session_.status));
  publish_diagnostics_(now);
  return true; // Consumed even after definite refusal. Never replay a submission.
}

void AldesUSB::observe_clock_(uint32_t raw, uint32_t at) {
  if (!clock_out_of_sync_) return;
  const uint32_t age = now_ms() - at;
  if (!time_source_) return;
  const auto reference = time_source_->now();
  time_t epoch;
  if (!reference.is_valid() || age > protocol::FRESH_MS ||
      !vacation_local_time(raw, epoch)) {
    return;
  }
  // Match the source to report receipt, even if presentation was deferred.
  const double delta = std::difftime(epoch, reference.timestamp) + age / 1000;
  publish_changed(clock_out_of_sync_, std::abs(delta) > 120.0);
}

void AldesUSB::publish_timestamp_(ObservedTextSensor *sensor, uint32_t raw) {
  if (sensor == nullptr) return;
  // An explicit cleared vacation date is meaningful, unlike stale/missing data.
  if (raw == 0 && (sensor == vacation_departure_ || sensor == vacation_return_)) {
    sensor->invalidate(); return;
  }
  FatDateTime date{};
  if (time_source_ == nullptr || !time_source_->now().is_valid() || !decode_fat_datetime(raw, date)) { return; }
  ESPTime local{};
  local.year = date.year; local.month = date.month; local.day_of_month = date.day;
  local.hour = date.hour; local.minute = date.minute; local.second = date.second;
  local.recalc_timestamp_local();
  auto roundtrip = ESPTime::from_epoch_local(local.timestamp);
  if (roundtrip.year != date.year || roundtrip.month != date.month || roundtrip.day_of_month != date.day ||
      roundtrip.hour != date.hour || roundtrip.minute != date.minute || roundtrip.second != date.second) {
    return;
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
  // Projection only. Never feed this report to admission, confirmation or memory.
  const uint8_t refresh = control_display_.refresh;
  control_display_.refresh = 0; // Preserve changes made by publication callbacks.
  uint8_t projected = 0;
  Report21 display = session_.report;
  if (control_display_.active || refresh) {
    display.setpoints = control_display_.setpoints;
    display.air = control_display_.air; display.ecs = control_display_.ecs;
    if (control_display_.active) {
      control_display_.apply(display, session_.pending());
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
        : (r != nullptr && r->candidate_valid[i] ? r->candidates[i] / 100.0f : NAN);
    if (z.climate != nullptr) z.climate->observed((fields & uint8_t((1U << i) | (1U << 6))) ? &display : r, temperature);
    if (publication != control_display_.publication) return;
    if (r != nullptr && r->candidate_valid[i])
      publish_changed(z.report_temperature, r->candidates[i] / 100.0f);
    if (publication != control_display_.publication) return;
  }
  const Report21 *air_report = fields & (1U << 6) ? &display : r;
  const Report21 *ecs_report = fields & (1U << 7) ? &display : r;
  if (air_ != nullptr && air_report != nullptr && air_report->air <= 8) air_->observed(size_t(air_report->air));
  if (publication != control_display_.publication) return;
  if (ecs_ != nullptr && ecs_report != nullptr && ecs_report->ecs <= 2) ecs_->observed(size_t(ecs_report->ecs));
  if (publication != control_display_.publication) return;
  if (r != nullptr) {
    uint8_t level = 0;
    switch (r->ecs_level) {
      case 24: level = 1; break;
      case 25: level = 2; break;
      case 50: level = 3; break;
      case 75: level = 4; break;
      case 100: level = 5; break;
      default: break;
    }
    if (level != 0) publish_changed(ecs_level_, float(level));
    for (size_t i = 0; i < unknown_words_.size(); i++)
      publish_changed(unknown_words_[i], float(r->unknown_words[i]));
    publish_changed(heating_setback_, r->heating_setback / 100.0f);
    if (model_aqua_ && r->household_composition <= 4) {
      static const char *const labels[] = {"2", "3", "4", "5", "5+"};
      publish_changed(household_composition_, std::string(labels[r->household_composition]));
    }
    publish_changed(unknown_86_, float(r->unknown_86));
  }
  if(r) publish_timestamp_(pac_clock_,r->clock);
  if(r) {publish_timestamp_(vacation_departure_,r->departure);publish_timestamp_(vacation_return_,r->return_date);}
  if(r) {if(vacation_departure_draft_) vacation_departure_draft_->observed(r->departure);if(vacation_return_draft_) vacation_return_draft_->observed(r->return_date);}
  // End the optimistic projection after publishing the observed rollback/readback.
  // Native entity states do not make the protocol available.
  if (!session_.pending()) control_display_.active = false;
}
void AldesUSB::publish_diagnostics_(uint32_t now) {
  const float values[] = {float(framer_.valid), last_valid_ ? (now-last_valid_at_)/1000.0f : NAN,
      float(framer_.resynchronized_frames), float(framer_.invalid + framer_.truncated - framer_.resynchronized_frames)};
  const bool publish_ages = !ages_published_ || now - last_age_publish_ >= 10000;
  for (size_t i = 0; i < diagnostic_sensors_.size(); i++) {
    if ((i == 1) && !publish_ages) continue;
    if (diagnostic_sensors_[i] != nullptr) publish_changed(diagnostic_sensors_[i], values[i]);
  }
  if (publish_ages) { ages_published_ = true; last_age_publish_ = now; }
  const bool data = (link_available_ && !tx_halted_) && last_valid_ && now-last_valid_at_<=(session_.active_page==0x20 ? 100000U : protocol::FRESH_MS);
  const bool writable = writes_available_(now);
  published_writable_ = writable;
  const bool flags[] = {link_available_, data, writable};
  for (size_t i = 0; i < diagnostic_binary_.size(); i++) if (diagnostic_binary_[i] != nullptr) publish_changed(diagnostic_binary_[i], flags[i]);
  const char *status = !persistence_ok_ ? "persistence_error_tx_disabled" :
      tx_halted_ ? "tx_halted_restart_required" :
      !(link_available_ && !tx_halted_) ? "link_unavailable" :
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
