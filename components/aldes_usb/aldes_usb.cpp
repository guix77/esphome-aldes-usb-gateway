// SPDX-License-Identifier: Apache-2.0
#include "aldes_usb.h"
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
  else if (command.kind == CommandKind::VACATION_CLEAR) std::snprintf(label,sizeof(label),"Vacation");
  else std::snprintf(label,sizeof(label),"Request");
  recovering_message_ = false;
  user_message(std::string(label) + ": " + message);
}
void AldesUSB::unavailable_message_(const Command &command) {
  if (session_.pending() || ack_active_ || manual_tx_pending_ || acquisition_phase_)
    command_message_(command, "Not sent. Another operation is in progress; try again.");
  else if (!allow_writes_) command_message_(command, "Not sent. Writes are disabled.");
  else if (!persistence_ok_) command_message_(command, "Not sent. Storage error; check the gateway.");
  else if (!usb::mounted() || restart_waiting_ || usb::reconnecting()) command_message_(command, "Not sent. Check the connection and try again.");
  else command_message_(command, "Not sent. Waiting for current system data; try again.");
}
void AldesUSB::update_transaction_message_(CommandStatus previous) {
  if (session_.status == previous) return;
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
bool AldesUSB::ControlDisplay::affects_zone(size_t index) const {
  return active && (kind == CommandKind::AIR || (kind == CommandKind::SETPOINT && zone == index));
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
  t.set_visual_min_temperature(parent_?parent_->temperature_limits()[0]:16); t.set_visual_max_temperature(parent_?parent_->temperature_limits()[3]:31); t.set_visual_temperature_step(0.5f);
  return t;
}
void ZoneClimate::control(const climate::ClimateCall &call) {
  if (call.get_preset().has_value() || !call.get_custom_preset().empty()) {
    parent_->zone_message(zone_, "Not sent. This setting is not supported."); ESP_LOGW(TAG, "Zone preset unsupported"); return;
  }
  if (call.get_mode().has_value()) {
    if (call.get_target_temperature().has_value()) { parent_->zone_message(zone_, "Not sent. Change mode and temperature separately."); ESP_LOGW(TAG, "Combined zone mode and target refused"); return; }
    parent_->request_zone_mode(zone_, *call.get_mode()); return;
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
void VacationClearButton::press_action() { parent_->request_vacation_clear(); }
void DebugK1Button::press_action() { parent_->request_debug_k1(increase_); }
void PongButton::press_action() { parent_->user_message(parent_->request_ack(0x4A) ? "Connection check requested." : "Connection check: Not sent. Wait and try again."); }
void AckButton::press_action() { parent_->user_message(parent_->request_ack(page_) ? "Diagnostic request accepted." : "Diagnostic request: Not sent. Wait and try again."); }
void ReconnectUSBButton::press_action() { parent_->user_message(parent_->request_usb_reconnect() ? "Reconnection started. Please wait." : "Reconnect: Not started. Wait and try again."); }
void ResetUSBButton::press_action() { parent_->user_message(parent_->request_usb_reset() ? "Connection reset started. Please wait." : "Connection reset: Not started. Wait and try again."); }

// NVS atomically commits the reservation before any recovery or USB restart.
// Counters survive reboot; with no trusted wall clock, a restored hourly
// budget is kept for a full hour of new uptime (conservative, never shortened).
struct Budget {
  uint32_t version{1};
  uint16_t used{0};
  uint8_t attempts{0}, restarts{0};
};
bool AldesUSB::load_budget_() {
  nvs_handle_t handle;
  if (nvs_open("aldes_usb", NVS_READWRITE, &handle) != ESP_OK) return false;
  Budget budget{}; size_t size = sizeof(budget);
  const esp_err_t result = nvs_get_blob(handle, "budget", &budget, &size);
  nvs_close(handle);
  if (result == ESP_ERR_NVS_NOT_FOUND) return true;
  constexpr uint16_t allowed = (1U << 0) | (1U << 5) | (1U << 6) | (1U << 7) | (1U << 8);
  if (result != ESP_OK || size != sizeof(budget) || budget.version != 1 || (budget.used & ~allowed) ||
      budget.attempts > 10 || budget.restarts > 3) return false;
  session_.restore_recovery(budget.used, budget.attempts);
  saved_used_ = budget.used; saved_attempts_ = budget.attempts; usb_restarts_ = budget.restarts;
  return true;
}
bool AldesUSB::save_budget_() {
  if (!persistence_ok_) return false;
  nvs_handle_t handle;
  if (nvs_open("aldes_usb", NVS_READWRITE, &handle) != ESP_OK) { persistence_ok_ = false; user_message("Storage error. Writes are disabled; check the gateway."); return false; }
  Budget budget{}; budget.used = session_.used_pages; budget.attempts = session_.recovery_attempts; budget.restarts = usb_restarts_;
  esp_err_t result = nvs_set_blob(handle, "budget", &budget, sizeof(budget));
  if (result == ESP_OK) result = nvs_commit(handle);
  nvs_close(handle);
  if (result != ESP_OK) { persistence_ok_ = false; session_.block_recovery(); user_message("Storage error. Writes are disabled; check the gateway."); return false; }
  saved_used_ = budget.used; saved_attempts_ = budget.attempts; return true;
}
// Application polling runs only after the loop has drained USB events.
bool AldesUSB::load_return_() {
  nvs_handle_t handle;
  if(nvs_open("aldes_usb",NVS_READWRITE,&handle)!=ESP_OK) return false;
  size_t size=sizeof(return_journal_);
  const auto result=nvs_get_blob(handle,"return",&return_journal_,&size); nvs_close(handle);
  if(result==ESP_ERR_NVS_NOT_FOUND) {return_journal_=ReturnJournal{};return true;}
  const bool valid=result==ESP_OK && size==sizeof(return_journal_) && return_journal_.version==1 && return_journal_.phase<=2 &&
      (!return_journal_.phase || (return_journal_.original>=500 && return_journal_.original<=3500 &&
       std::abs(int(return_journal_.original)-int(return_journal_.temporary))==50 && return_journal_.mode>=1 && return_journal_.mode<=8));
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
  uint32_t version{1}; char identity[64]{}; uint8_t aqua{0}; std::array<float,4> values{};
};
}
bool AldesUSB::valid_limits_(const std::array<float,4> &v) {
  for(float value:v) if(!std::isfinite(value) || value<5 || value>35 || std::fabs(value*2-std::round(value*2))>0.001f) return false;
  return v[0]<v[1] && v[2]<v[3];
}
bool AldesUSB::load_limits_() {
  if(fallback_limits_set_) {setpoint_limits_=fallback_limits_;limits_source_="yaml";}
  if(pac_identity_.empty() || pac_identity_.size()>63) return true;
  nvs_handle_t handle;
  if(nvs_open("aldes_usb",NVS_READWRITE,&handle)!=ESP_OK) return false;
  LimitsCache cache;size_t size=sizeof(cache);
  auto result=nvs_get_blob(handle,"limits",&cache,&size);nvs_close(handle);
  if(result==ESP_ERR_NVS_NOT_FOUND) return true;
  if(result!=ESP_OK || size!=sizeof(cache) || cache.version!=1 || cache.aqua!=model_aqua_ ||
     std::memcmp(cache.identity,pac_identity_.c_str(),pac_identity_.size()+1)!=0 || !valid_limits_(cache.values)) return true;
  setpoint_limits_=cache.values;limits_source_="persistent";return true;
}
void AldesUSB::invalidate_technical_() {
  for(unsigned i=6;i<secondary_sensors_.size();i++)
    if((i<=11 || i>=22) && secondary_sensors_[i]) secondary_sensors_[i]->invalidate();
}
void AldesUSB::observe_limits_(const std::array<float,4> &values) {
  if(!valid_limits_(values)) {ESP_LOGW(TAG,"Invalid report 0x22 temperature limits ignored");return;}
  const bool changed=(std::strcmp(limits_source_,"persistent")!=0 && !limits_seen_) || setpoint_limits_!=values;
  setpoint_limits_=values;limits_seen_=true;limits_source_="report_22";
  if(!changed || pac_identity_.empty() || pac_identity_.size()>63 || !persistence_ok_) return;
  LimitsCache cache;std::memcpy(cache.identity,pac_identity_.c_str(),pac_identity_.size()+1);
  cache.aqua=model_aqua_;cache.values=values;
  nvs_handle_t handle;
  if(nvs_open("aldes_usb",NVS_READWRITE,&handle)!=ESP_OK) {ESP_LOGW(TAG,"Cannot persist PAC temperature limits");return;}
  auto result=nvs_set_blob(handle,"limits",&cache,sizeof(cache));
  if(result==ESP_OK) result=nvs_commit(handle);
  nvs_close(handle);
  if(result!=ESP_OK) ESP_LOGW(TAG,"Cannot persist PAC temperature limits; current limits retained");
}
bool AldesUSB::request_acquisition(uint8_t page) {
  const uint32_t now=now_ms();
  if(page==0x21) {
    if(return_journal_.phase) {user_message("Return transaction in progress. Waiting for confirmation.");return true;}
    if(acquisition_phase_==WAIT_STABLE) {finish_acquisition_(now);user_message("Queued acquisition cancelled. Normal operation active.");return true;}
    if(acquisition_phase_==TECHNICAL) {stop_monitoring_=true;invalidate_technical_();user_message("Return to normal operation requested.");return true;}
    if(session_.available(now)) {user_message("Normal operation active.");return true;}
    if(acquisition_phase_) {user_message("Another operation is in progress. Try again.");return false;}
  }
  if(page!=0x20 && page!=0x22 && page!=0x23 && page!=0x24 && page!=0x21) return false;
  uint16_t target=0,current=0;
  const bool resuming=page==0x21 && session_.report24_k1(now,current);
  if(!resuming) current=session_.report.setpoints[0];
  auto refused=[&](const char *reason) { user_message(std::string("Acquisition not started: ")+reason+"."); return false; };
  if(shutting_down_) return refused("gateway is shutting down");
  if(acquisition_phase_ || session_.pending() || ack_active_ || manual_tx_pending_) return refused("another operation is in progress");
  if(!persistence_ok_) return refused("persistent storage is unavailable");
  if(restart_waiting_ || usb_reset_phase_!=USBResetPhase::IDLE) return refused("USB restart or reset is in progress");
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
  manual_hold_=true;
  user_message(resuming?"Returning to normal operation.":"Acquisition started. User commands temporarily unavailable.");
  return true;
}

bool AldesUSB::return_target_(uint16_t current,uint16_t &target,const char **reason) const {
  auto refused=[&](const char *message) { if(reason) *reason=message; return false; };
  if(!allow_writes_) return refused("settings writes are disabled");
  if(!temporary_return_) return refused("temporary K1 return is not authorized (secondary_polling.allow_temporary_setpoint_return)");
  if(model_aqua_) return refused("temporary K1 return is not supported for AquaAIR");
  if(!zones_[0].enabled) return refused("K1 is not configured");
  if(!current) return refused("K1 is off or has no active setpoint");
  if(current%50) return refused("K1 setpoint is not in 0.5 degree steps");
  if(session_.report.air<1 || session_.report.air>8) return refused("PAC air mode is off or unknown");
  const bool cool=session_.report.air>=5;

  const float low=setpoint_limits_[cool?2:0], high=setpoint_limits_[cool?3:1];
  if(!std::isfinite(low) || !std::isfinite(high) || low<5 || high>35 || low>=high) return refused("effective temperature limits are invalid");
  if(current<low*100 || current>high*100) return refused("K1 setpoint is outside the effective temperature limits");
  const int preferred=int(current)+(cool?50:-50);
  for(int candidate : {preferred,int(current)+(cool?-50:50)}) {
    if(candidate>=low*100 && candidate<=high*100) {target=uint16_t(candidate);return true;}
  }
  return refused("no 0.5 degree K1 variation fits the effective temperature limits");
}
void AldesUSB::finish_acquisition_(uint32_t now,bool suspended) {
  acquisition_phase_=ACQ_IDLE; acquisition_finished_=now;acquisition_finished_valid_=true;
  acquisition_suspended_=suspended; technical24_seen_=false;
  // Recovery/manual hold is released by the ordinary fresh-21 stabilization path.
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
  if(!allow_writes_) return refused("writes disabled");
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
    if(!usb::mounted() || usb::reconnecting() || usb::generation()!=transport_generation_) return refused("USB changed during restore journal commit");
    if(!session_.begin(command,now)) return refused("restore session admission refused");
  } else {
    uint16_t current=0,target=0;
    if(!session_.report24_k1(now,current) || !return_target_(current,target) || target!=value) return false;
    return_journal_.original=current;return_journal_.temporary=value;return_journal_.phase=1;return_journal_.mode=session_.report.air;
    if(!save_return_()) return refused("return journal commit failed");
    now=now_ms();
    if(!usb::idle() || usb::pending_events()) {return_deferred_=true;return_failure_="USB events arrived during journal commit";return false;}
    if(!usb::mounted() || usb::reconnecting() || usb::generation()!=transport_generation_) return refused("USB changed during nudge journal commit");
    if(!session_.report24_k1(now,current) || current!=return_journal_.original) return refused("fresh report 0x24 K1 evidence changed during commit");
    if(!session_.begin_k1_variation(command,now,setpoint_limits_[i],setpoint_limits_[i+1])) return refused("nudge session admission refused");
  }
  if(!usb::submit(command.frame.bytes.data(),command.frame.size)) {session_.delivered(false,now);return refused("USB submission refused");}
  acquisition_phase_=restore?RESTORE_PENDING:NUDGE_PENDING;
  ESP_LOGW(TAG,"Automatic return K1=%u, restoring=%u; awaiting delivery and report 0x21",unsigned(value),restore);
  return true;
}
void AldesUSB::service_acquisition_(uint32_t now) {
  const bool idle=usb::mounted() && usb::idle() && !usb::pending_events() && usb::generation()==transport_generation_ &&
      !restart_waiting_ && usb_reset_phase_==USBResetPhase::IDLE && persistence_ok_ &&
      !session_.pending() && !ack_active_ && !manual_tx_pending_;
  // Reconciliation owns the component even when automatic polling is disabled.
  if(return_journal_.phase && !acquisition_phase_) acquisition_phase_=RECONCILE;
  if(acquisition_phase_>=NUDGE_PENDING) {
    if(session_.pending()) return;
    if(!idle || !session_.available(now)) {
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
    if(session_.report.air!=return_journal_.mode || !allow_writes_) {
      acquisition_suspended_=true;user_message("K1 restoration needs attention: mode or permissions changed.");return;
    }
    // After a nudge timeout or reboot, fresh observations are required before restoration.
    if(!session_.write_ready(now)) return;
    if(!submit_return_(return_journal_.original,true,now) && !return_deferred_) {acquisition_suspended_=true;user_message(std::string("Restoration refused: ")+return_failure_);}
    return;
  }
  const bool monitoring_timeout=requested_page_==0x24 && technical24_seen_;
  if(acquisition_phase_ && !session_.pending() && !manual_tx_pending_ &&
     (!usb::mounted() || (monitoring_timeout ? now-technical24_at_>=monitoring_duration_+90000 : now-acquisition_started_>=540000U))) {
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
        acquisition_phase_=TECHNICAL;acquisition_controls_=1;manual_hold_=true;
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
      if(requested_page_==0x24 && !stop_monitoring_ && now-technical24_at_<monitoring_duration_) return;
      if(!stop_monitoring_ && now-technical24_at_<20000) return;
      uint16_t current=0,target=0;
      return_failure_="fresh K1 or admissible variation unavailable";
      if(!session_.report24_k1(now,current) || !return_target_(current,target)) {finish_acquisition_(now,true);return;}
      if(!submit_return_(target,false,now)) {
        ESP_LOGW(TAG,"Return refused: %s",return_failure_);
        if(!return_deferred_ || now-technical24_at_>=monitoring_duration_+90000) finish_acquisition_(now,true);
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
  if(!idle || manual_hold_ || !session_.ready(now) || (secondary_polling_ && now-user_activity_at_<60000) ||
     (acquisition_finished_valid_ && now-acquisition_finished_<60000)) return;
  auto due=[&](unsigned i,uint32_t interval){return !report_seen_[i] || (interval && now-report_seen_at_[i]>=interval);};
  // Energy retains its existing opt-in interval. Initial energy is immediate with secondary polling enabled.
  if(energy_interval_ && ((!report_seen_[4] && !energy_attempted_) || now-energy_last_>=energy_interval_) &&
     (!report_seen_[4] || now-report_seen_at_[4]>=energy_interval_)) {
    if(request_ack(0x25,AckOrigin::CONTROLLER)) {energy_attempted_=true;acquisition_phase_=ENERGY_REQUESTED;energy_last_=now;acquisition_started_=now;}
    return;
  }
  uint16_t target=0;
  if(!acquisition_suspended_ && secondary_polling_ && (!technical_attempted_ || now-technical_attempt_at_>=technical_interval_) && session_.age(now)<=FRESH_MS &&
     (due(0,0) || due(1,configuration_interval_) || due(2,configuration_interval_) || due(3,technical_interval_)) &&
     return_target_(session_.report.setpoints[0],target)) {
    if(request_ack(0x21,AckOrigin::CONTROLLER)) {technical_attempted_=true;technical_attempt_at_=now;acquisition_phase_=TECHNICAL;acquisition_started_=now;acquisition_controls_=1;technical24_seen_=false;}
  }
}

void AldesUSB::setup() {
  user_message("Starting. Waiting for connection."); startup_message_ = true;
  session_.set_options(allow_writes_, automatic_recovery_);
  for (auto &zone : zones_) if (zone.enabled && zone.climate) zone.climate->init_memory();
  persistence_ok_ = load_budget_() && load_return_();
  if(!load_limits_()) ESP_LOGW(TAG,"Limits cache unavailable; fallback limits used");
  if (return_journal_.phase) acquisition_phase_=RECONCILE;
  if (!persistence_ok_) { session_.set_options(false, false); user_message("Storage error. Writes are disabled; check the gateway."); ESP_LOGE(TAG, "Recovery budget unavailable; all transmissions disabled"); }
  usb::set_detailed_tracing(detailed_logging_());
  framer_.set_callback(frame_callback_, this);
  framer_.set_rejected_callback(rejected_callback_);
  if (!usb::start()) { user_message("Connection failed. Check the gateway and cable."); ESP_LOGE(TAG, "TinyUSB driver installation failed"); mark_failed(); return; }
  transport_generation_ = usb::generation();
  publish_(now_ms()); publish_diagnostics_(now_ms());
}
void AldesUSB::on_shutdown() {
  invalidate_technical_();
  shutting_down_ = true; session_.transport_fault(); last_valid_=false; usb::stop();
  if (control_display_.active) publish_(now_ms());
}
void AldesUSB::dump_config() {
  ESP_LOGCONFIG(TAG, "Aldes USB: ConnectBox 0483:5740, native GPIO19/20, ESP-IDF");
  ESP_LOGCONFIG(TAG, "  Developer: %s; settings writes: %s; bounded recovery: %s", YESNO(developer_mode_),
                YESNO(allow_writes_), YESNO(automatic_recovery_));
  ESP_LOGCONFIG(TAG, "  Zone temperatures use the PAC report unless an external sensor is configured");
  ESP_LOGCONFIG(TAG, "  Reset USB stack: full esp_tinyusb cycle, 1 s off, 5 s manual cooldown");
  ESP_LOGCONFIG(TAG, "  Detailed USB/raw tracing: %s; debug reconnect uses a 1 s soft detach", YESNO(detailed_logging_()));
}
bool AldesUSB::request_ack(uint8_t page, AckOrigin origin) {
  const bool controlled=origin==AckOrigin::CONTROLLER;
  const uint32_t now=now_ms();
  const uint32_t freshness=session_.active_page==0x20 ? 100000U : protocol::FRESH_MS;
  if ((acquisition_phase_ && !controlled) || ((page<0x20 || page>0x28) && page!=0x4A) ||
      (page==0x4A && (!ping_valid_ || session_.active_page!=0x4A)) || (!developer_mode_ && !controlled) ||
      !persistence_ok_ || shutting_down_ || restart_waiting_ || usb_reset_phase_!=USBResetPhase::IDLE ||
      ack_active_ || manual_tx_pending_ || session_.pending() || !last_valid_ || session_.active_page==0 ||
      now-last_valid_at_>freshness || !usb::idle() || usb::pending_events() ||
      usb::generation()!=transport_generation_ || (ack_used_ && now-ack_last_<5000)) {
    if (page==0x4A && !ping_valid_) ESP_LOGW(TAG,"Pong refused: active frame is not the exact valid Ping");
    ESP_LOGW(TAG,"ACK 0x%02X refused: unavailable, busy or cooldown active",page);
    if (developer_mode_) {
      ESP_LOGD(TAG,"ACK guards developer=%u persistence=%u shutdown=%u restart=%u reset_idle=%u "
                   "active_tx=%u pending=%u session_pending=%u active_page=0x%02X fresh=%u "
                   "usb_idle=%u events=%u generation=%u cooldown=%u",
               developer_mode_,persistence_ok_,shutting_down_,restart_waiting_,usb_reset_phase_==USBResetPhase::IDLE,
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
  manual_hold_=true; manual_tx_pending_=true; manual_tx_at_=now; session_.block_recovery();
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
bool AldesUSB::request_usb_reconnect() {
  if (ack_active_ || manual_tx_pending_ || !developer_mode_ || acquisition_phase_ || shutting_down_ || restart_waiting_ ||
      usb_reset_phase_ != USBResetPhase::IDLE || session_.pending() ||
      !usb::request_reconnect()) {
    ESP_LOGW(TAG, "Reconnect USB refused: requires developer mode and an idle, running USB stack");
    return false;
  }
  // Invalidate immediately, even if the host never observes the pull-up change.
  session_.set_mounted(false); last_valid_=false; framer_.reset();
  publish_(now_ms()); publish_diagnostics_(now_ms());
  ESP_LOGI(TAG, "Reconnect USB requested; no application frame will be sent by this action");
  return true;
}
bool AldesUSB::request_usb_reset() {
  if (ack_active_ || manual_tx_pending_ || !developer_mode_ || acquisition_phase_ || shutting_down_ || restart_waiting_ ||
      usb_reset_phase_ != USBResetPhase::IDLE || session_.pending() || !usb::idle() ||
      !persistence_ok_ || (manual_reset_used_ && now_ms() - manual_reset_at_ < 5000)) {
    ESP_LOGW(TAG, "Reset USB stack refused: requires developer mode, idle stack, healthy persistence and 5 s manual cooldown");
    return false;
  }
  manual_reset_used_ = true; manual_reset_at_ = now_ms();
  usb_reset_phase_ = USBResetPhase::STOP_QUEUED;
  session_.set_mounted(false); last_valid_=false; framer_.reset();
  publish_(now_ms()); publish_diagnostics_(now_ms());
  ESP_LOGI(TAG, "FULL USB @%lu manual reset requested; no application frame, no replay",
           (unsigned long) now_ms());
  return true;
}
void AldesUSB::service_usb_reset_() {
  // Called only from the ESPHome loop, never from the task that uninstall deletes.
  if (usb_reset_phase_ == USBResetPhase::STOP_QUEUED) {
    ESP_LOGI(TAG, "FULL USB @%lu tinyusb_driver_uninstall begin", (unsigned long) now_ms());
    if (!usb::stop()) {
      usb_reset_phase_ = USBResetPhase::FAILED;
      ESP_LOGE(TAG, "FULL USB @%lu uninstall failed; no reinstall or retry", (unsigned long) now_ms());
      publish_diagnostics_(now_ms()); mark_failed();
      return;
    }
    // Start the interval after successful teardown, not at the button press.
    usb_reset_stopped_at_ = now_ms();
    usb_reset_phase_ = USBResetPhase::OFF;
    ESP_LOGI(TAG, "FULL USB @%lu driver uninstalled; USB off for at least 1000 ms", (unsigned long) usb_reset_stopped_at_);
  }
  if (usb_reset_phase_ != USBResetPhase::OFF || now_ms() - usb_reset_stopped_at_ < 1000) return;
  ESP_LOGI(TAG, "FULL USB @%lu tinyusb_driver_install begin (DCD Slave/IRQ)", (unsigned long) now_ms());
  if (!usb::start(true)) {
    usb_reset_phase_ = USBResetPhase::FAILED;
    ESP_LOGE(TAG, "FULL USB @%lu install failed; no retry", (unsigned long) now_ms());
    publish_diagnostics_(now_ms()); mark_failed();
    return;
  }
  usb_reset_phase_ = USBResetPhase::IDLE;
  ESP_LOGI(TAG, "FULL USB @%lu driver installed; waiting for new host enumeration", (unsigned long) now_ms());
  publish_diagnostics_(now_ms());
}
void AldesUSB::log_usb_traces_() {
  usb::Trace trace;
  for (size_t count = 0; count < 64 && usb::pop_trace(trace); count++) {
    const unsigned long at = trace.at;
    switch (trace.kind) {
      case usb::TraceKind::SETUP:
        if (trace.request_type == 0x80 && trace.request == 6) {
          const char *type = trace.value >> 8 == 1 ? "device" : trace.value >> 8 == 2 ? "configuration" :
                             trace.value >> 8 == 3 ? "string" : "other";
          ESP_LOGD(TAG, "ENUM @%lu GET_DESCRIPTOR %s type=0x%02X index=%u langid=0x%04X length=%u", at, type,
                   trace.value >> 8, trace.value & 0xFF, trace.index, trace.length);
        } else {
          ESP_LOGD(TAG, "CTRL @%lu SETUP bmRequestType=0x%02X bRequest=0x%02X wValue=0x%04X wIndex=0x%04X wLength=%u",
                   at, trace.request_type, trace.request, trace.value, trace.index, trace.length);
        }
        break;
      case usb::TraceKind::IRQ_REGISTERED: ESP_LOGD(TAG, "EP0 USB IRQ observer registered"); break;
      case usb::TraceKind::IRQ_REGISTER_FAILED: ESP_LOGW(TAG, "EP0 USB IRQ registration failed"); break;
      case usb::TraceKind::CLASS_RESET: ESP_LOGI(TAG, "BUS @%lu class reset callback", at); break;
      case usb::TraceKind::EP0_LIMIT: ESP_LOGD(TAG, "EP0 @%lu IRQ trace limit reached (32); bus/reset snapshots continue", at); break;
      case usb::TraceKind::EP0_IRQ:
      case usb::TraceKind::EP0_AFTER_RESET:
      case usb::TraceKind::EP0_POLL: {
        const auto &s = trace.ep0;
        const char *stage = trace.kind == usb::TraceKind::EP0_IRQ ? "irq-before" :
                            trace.kind == usb::TraceKind::EP0_AFTER_RESET ? "reset-after" : "poll";
        ESP_LOGD(TAG, "EP0 @%lu %s reset=%lu +%ums active=%08lX GINT=%08lX/%08lX DAINT=%08lX/%08lX",
                 at, stage, (unsigned long) s.reset_id, trace.value, (unsigned long) s.active,
                 (unsigned long) s.gintsts, (unsigned long) s.gintmsk, (unsigned long) s.daint, (unsigned long) s.daintmsk);
        if (s.active & (1U << 4)) {
          ESP_LOGD(TAG, "FIFO @%lu RXFLVL GRXSTSR=%08lX ep=%lu bytes=%lu pktsts=%lu (non-popping peek)", at,
                   (unsigned long) s.rx_status, (unsigned long) (s.rx_status & 15U),
                   (unsigned long) ((s.rx_status >> 4) & 0x7FFU), (unsigned long) ((s.rx_status >> 17) & 15U));
        }
        ESP_LOGD(TAG, "EP0 @%lu OUT ctl=%08lX int=%08lX size=%08lX dma=%08lX mask=%08lX",
                 at, (unsigned long) s.out_ctl, (unsigned long) s.out_int, (unsigned long) s.out_size,
                 (unsigned long) s.out_dma, (unsigned long) s.doepmsk);
        ESP_LOGD(TAG, "EP0 @%lu IN ctl=%08lX int=%08lX size=%08lX dma=%08lX mask=%08lX",
                 at, (unsigned long) s.in_ctl, (unsigned long) s.in_int, (unsigned long) s.in_size,
                 (unsigned long) s.in_dma, (unsigned long) s.diepmsk);
        ESP_LOGD(TAG, "EP0 @%lu core=%08lX hw=%08lX AHB=%08lX USB=%08lX DCFG=%08lX DCTL=%08lX DSTS=%08lX",
                 at, (unsigned long) s.gsnpsid, (unsigned long) s.ghwcfg2, (unsigned long) s.gahbcfg,
                 (unsigned long) s.gusbcfg, (unsigned long) s.dcfg, (unsigned long) s.dctl, (unsigned long) s.dsts);
        break;
      }
      case usb::TraceKind::BUS_RESET: ESP_LOGI(TAG, "BUS @%lu reset speed=%u", at, trace.value); break;
      case usb::TraceKind::UNPLUGGED: ESP_LOGI(TAG, "BUS @%lu unplugged", at); break;
      case usb::TraceKind::MOUNT: ESP_LOGI(TAG, "ENUM @%lu mount (SET_CONFIGURATION accepted)", at); break;
      case usb::TraceKind::UNMOUNT: ESP_LOGI(TAG, "ENUM @%lu unmount", at); break;
      case usb::TraceKind::SUSPEND: ESP_LOGI(TAG, "BUS @%lu suspend remote_wakeup=%u", at, trace.value); break;
      case usb::TraceKind::RESUME: ESP_LOGI(TAG, "BUS @%lu resume", at); break;
      case usb::TraceKind::DISCONNECT: ESP_LOGI(TAG, "BUS @%lu tud_disconnect OK; soft detach for at least 1000 ms", at); break;
      case usb::TraceKind::CONNECT: ESP_LOGI(TAG, "BUS @%lu tud_connect OK; waiting for host enumeration", at); break;
      case usb::TraceKind::DISCONNECT_FAILED: ESP_LOGW(TAG, "BUS @%lu tud_disconnect failed; no retry", at); break;
      case usb::TraceKind::CONNECT_FAILED: ESP_LOGW(TAG, "BUS @%lu tud_connect failed; no retry", at); break;
    }
  }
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
  ESP_LOGD(TAG,"Rejected RX: %s; captured=%u",reason,unsigned(size));
  self->log_frame_("Rejected RX",data,size);
}
void AldesUSB::frame_callback_(void *context, const Frame &frame) { static_cast<AldesUSB *>(context)->on_frame_(frame); }
void AldesUSB::on_frame_(const Frame &frame) {
  if(frame.opcode()!=0x24) invalidate_technical_();
  protocol::Secondary secondary;
  if(protocol::decode_secondary(frame,model_aqua_,secondary)) {
    const uint8_t pages[]={0x20,0x22,0x23,0x24,0x26};
    for(unsigned i=0;i<5;i++) if(frame.opcode()==pages[i]) {report_seen_[i]=true;report_seen_at_[i]=frame_at_;}
    if(acquisition_phase_==TECHNICAL && frame.opcode()==0x24 && !technical24_seen_) {technical24_seen_=true;technical24_at_=frame_at_;}
    if(requested_page_==frame.opcode()) {requested_seen_=true;user_message(requested_page_==0x24?"Technical monitoring active. Use Resume normal operation to exit.":"Requested report received. Returning to normal operation.");}
    if(secondary.page==0x22) {std::array<float,4> limits;for(unsigned i=0;i<4;i++)limits[i]=float(secondary.values[i]);observe_limits_(limits);}
    const unsigned base=secondary.page==0x20?0:secondary.page==0x22?2:secondary.page==0x24?6:12;
    for(unsigned i=0;i<secondary.count;i++) {
      if(secondary.page==0x22 && i<4) {
        std::array<float,4> limits;for(unsigned j=0;j<4;j++) limits[j]=float(secondary.values[j]);
        if(!valid_limits_(limits)) continue;
      }
      if(secondary.page==0x24 && (stop_monitoring_ || return_journal_.phase)) continue;
      const unsigned index = secondary.page==0x22 && i>=4 ? 20+i-4 : secondary.page==0x24 && i==secondary.count-1 ? 22 : secondary.page==0x24 && !model_aqua_ && i>=3 ? 23+i-3 : base+i;
      const double value=secondary.values[i];
      if((secondary.page==0x24 && index!=27 && value==-40) || !std::isfinite(value)) { if(secondary_sensors_[index]) secondary_sensors_[index]->invalidate(); }
      else publish_changed(secondary_sensors_[index],float(value));
    }
  }
  protocol::Schedule23 schedule;
  const bool schedule_valid=protocol::decode23(frame,schedule);
  if(schedule_valid) {report_seen_[2]=true;report_seen_at_[2]=frame_at_;if(requested_page_==0x23) {requested_seen_=true;user_message("Requested report received. Returning to normal operation.");}}
  if(schedule_valid) for(unsigned program=0;program<4;program++) {
    std::string state;
    for(unsigned day=0;day<7;day++){char row[32];std::snprintf(row,sizeof(row),"%s%06lX",day?" ":"",(unsigned long)(schedule.days[program][day]&0xFFFFFF));state+=row;}
    publish_changed(secondary_texts_[program],state);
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
  const auto before_status=session_.status;
  const auto before_sequence = session_.report_sequence;
  session_.observe(frame, frame_at_);
  uint16_t observed_k1=0; uint8_t k1_source=0; uint32_t k1_at=0;
  if (session_.observed_k1(observed_k1,k1_source,k1_at) && k1_source==frame.opcode() && k1_at==frame_at_)
    debug_k1_generation_=transport_generation_;
  if (frame.opcode() == 0x21 && !last_valid_) {
    recovering_message_ = true; user_message("Connection problem. Waiting for recovery checks.");
  }
  if (session_.report_sequence != before_sequence) {
    if (recovering_message_) recovery_message_();
    else if (startup_message_ && session_.write_ready(frame_at_)) user_message(allow_writes_ ? "Connected. Ready." : "Connected. Read-only mode.");
  }
  update_transaction_message_(before_status);
  if (session_.report_sequence != before_sequence) {
    debug_mode_generation_=transport_generation_;
    control_display_.observe(session_.report);
    if (session_.report.air <= 8) for (size_t i=0;i<zones_.size();i++) {
      if (zones_[i].enabled && zones_[i].climate &&
          !(session_.pending() && session_.command().kind == CommandKind::SETPOINT && session_.command().zone == i))
        zones_[i].climate->remember(session_.report.setpoints[i]);
    }
  }

  if(before_status!=session_.status && session_.status==protocol::CommandStatus::CONFIRMED) ESP_LOGI(TAG,"Settings confirmed by new matching report 0x21 (USB completion alone was not sufficient)");

  if (manual_hold_ && !ack_active_ && !manual_tx_pending_ && session_.ready(frame_at_))
    manual_hold_ = false;

  if (developer_mode_) {
    ESP_LOGD(TAG, "RX page=0x%02X length=%u valid; reports21=%lu", frame.opcode(), frame.size,
             static_cast<unsigned long>(session_.report_sequence));
  }
  log_frame_("RAW RX",frame.bytes.data(),frame.size);
}
void AldesUSB::cancel_transport_(uint32_t now) {
  invalidate_technical_();
  acquisition_response_seen_=false;
  const auto before = session_.status;
  session_.transport_fault(); session_.set_mounted(false); last_valid_=false; framer_.reset();
  recovering_message_ = true;
  if (before == CommandStatus::USB_PENDING || before == CommandStatus::AWAITING_READBACK) update_transaction_message_(before);
  else user_message("Connection interrupted. Check the gateway and cable.");
  if (!usb::stop()) {
    ESP_LOGE(TAG, "USB controller shutdown failed; restart disabled"); mark_failed(); return;
  }
  restart_waiting_ = true; stopped_at_ = now;
  ESP_LOGW(TAG, "USB transfer aborted; delivery unknown; no replay. USB restart in 30 s");
}
void AldesUSB::loop() {
  if (shutting_down_) return;
  service_usb_reset_();
  uint32_t now = now_ms();
  usb::service_reconnect(now);
  usb::service_diagnostics();
  log_usb_traces_();
  if (usb_reset_phase_ != USBResetPhase::IDLE) return;
  if (restart_waiting_ && now - stopped_at_ >= 30000 && persistence_ok_ && usb_restarts_ < 3) {
    usb_restarts_++;
    if (!save_budget_()) return;
    restart_waiting_ = false;
    if (!usb::start()) { user_message("Connection failed. Check the gateway and cable."); ESP_LOGE(TAG, "USB restart failed"); mark_failed(); return; }
    ESP_LOGI(TAG, "USB restarted without replaying a command");
  }
  const bool was_pending = session_.pending();
  const auto status_at_start = session_.status;
  const uint32_t generation = usb::generation();
  if (transport_generation_ != generation) {
    transport_generation_ = generation;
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
    acquisition_response_seen_=false;
    recovering_message_ = true; if (!session_.pending()) user_message("Connection problem. Waiting for recovery checks.");
    seen_overflows_ = stats.overflows; seen_errors_ = errors;
    if (manual_tx_pending_) { manual_tx_pending_ = false; ESP_LOGE(TAG, "Manual page-control receive gap; delivery unknown, no retry"); cancel_transport_(now); }
    session_.transport_fault(); last_valid_=false; framer_.reset();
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
        acquisition_response_seen_=false;
        recovering_message_ = true; if (!session_.pending()) user_message("Connection problem. Waiting for recovery checks.");
        if (manual_tx_pending_) { manual_tx_pending_ = false; ESP_LOGE(TAG, "Manual page-control invalid frame; delivery unknown, no retry"); cancel_transport_(now); }
        const auto before = session_.status;
        const bool single_checksum = framer_.checksum_errors - old_checksums == 1 &&
            framer_.invalid + framer_.truncated - failures == 1;
        session_.application_rx_fault(single_checksum); last_valid_=false;
        ESP_LOGW(TAG, "Application RX framing rejected: command %s -> %s; RX packet size=%u at=%lu; no replay",
                 command_status_name(before), command_status_name(session_.status), unsigned(event.size), (unsigned long)event.at);
        log_frame_("Trigger RX packet",event.data,event.size);
        if (session_.status == CommandStatus::DELIVERY_UNKNOWN) { ESP_LOGW(TAG,"USB stop reason: framing before delivery confirmation"); cancel_transport_(now); break; }
      }
    } else if (event.kind == usb::EventKind::RESET) {
      acquisition_response_seen_=false;
      if (manual_tx_pending_) { manual_tx_pending_ = false; ack_active_=false; ESP_LOGE(TAG, "Manual page-control USB reset; delivery unknown, no retry"); }
      const bool pending_before_reset = session_.pending();
      framer_.reset();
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
  if (now - budget_window_ >= 3600000) {
    budget_window_ = now; usb_restarts_ = 0;
    // Session::tick resets its independent recovery counter on the same window.
    session_.tick(now); save_budget_();
  }
  const auto before_expiry = framer_.truncated;
  framer_.expire(now);
  if (framer_.truncated != before_expiry) {
    recovering_message_ = true; if (!session_.pending()) user_message("Connection problem. Waiting for recovery checks.");
    session_.application_rx_fault(false); last_valid_ = false;
    if (session_.status == CommandStatus::DELIVERY_UNKNOWN) cancel_transport_(now);
  }
  session_.tick(now);
  update_transaction_message_(status_at_start);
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

  Command recovery;
  if (!acquisition_suspended_ && !return_journal_.phase && !acquisition_phase_ && !manual_hold_ && !ack_active_ && !usb::reconnecting() && persistence_ok_ && session_.next_recovery(recovery, now)) {
    if (!save_budget_()) { session_.delivered(false, now); }
    else if (!session_.recovery_evidence_current(uint8_t(recovery.value), now_ms()) || usb::pending_events() ||
             usb::generation() != transport_generation_) {
      // NVS may have blocked or a newer USB event may have arrived. Consume
      // the durable reservation without sending on stale/unprocessed evidence.
      session_.delivered(false, now_ms());
    }
    else if (!usb::submit(recovery.frame.bytes.data(), recovery.frame.size)) { session_.delivered(false, now); }
    else ESP_LOGI(TAG, "Reserved recovery page 0x%02X, attempt %u/10", unsigned(recovery.value), session_.recovery_attempts);
  }
  if (persistence_ok_ && (saved_used_ != session_.used_pages || saved_attempts_ != session_.recovery_attempts)) save_budget_();
  now = now_ms();  // Logging/NVS may have blocked since RX processing.
  if (now - last_publish_ >= 1000 || session_.available(now) != published_available_) { publish_(now); last_publish_ = now; }
  if (now - last_diagnostics_ >= 1000 || writes_available_(now) != published_writable_) {
    publish_diagnostics_(now); last_diagnostics_ = now;
  }
}
void AldesUSB::request_debug_k1(bool increase) {
  const uint32_t now = now_ms();
  uint16_t current=0; uint8_t source=0; uint32_t observed_at=0;
  if (!developer_mode_ || !allow_writes_ || !zones_[0].enabled || !persistence_ok_ ||
      shutting_down_ || restart_waiting_ || usb_reset_phase_ != USBResetPhase::IDLE ||
      !usb::mounted() || usb::reconnecting() || !usb::idle() || usb::pending_events() ||
      usb::generation() != transport_generation_ || session_.pending() || ack_active_ ||
      manual_tx_pending_ || acquisition_phase_ || !last_valid_) {
    zone_message(0, "Not sent. Enable debug writes and wait for an idle connection.");
    ESP_LOGW(TAG, "Debug K1 refused: permissions, persistence or transport unavailable"); return;
  }
  // A fresh K1 may come from 0x21 or 0x24. Mode must have been observed in
  // 0x21; do not infer heating from a default/unknown mode on a 0x24-only boot.
  if (!session_.observed_k1(current,source,observed_at) || now-observed_at > FRESH_MS ||
      debug_k1_generation_!=transport_generation_ || debug_mode_generation_!=transport_generation_ ||
      !current || current%50 || !session_.report_sequence || session_.report.air<1 || session_.report.air>8) {
    zone_message(0, "Not sent. Waiting for a fresh K1 setting and a known active air mode.");
    ESP_LOGW(TAG, "Debug K1 refused: stale/invalid setting or unknown/off air mode"); return;
  }
  const unsigned index=session_.report.air>=5 ? 2 : 0;
  const float minimum=setpoint_limits_[index], maximum=setpoint_limits_[index+1];
  const int target=int(current)+(increase?50:-50);
  Command command;
  if (current<minimum*100 || current>maximum*100 ||
      !setpoint_command(0,target/100.0f,command,minimum,maximum)) {
    zone_message(0, "Not sent. Temperature is outside the applicable limits.");
    ESP_LOGW(TAG, "Debug K1 refused: effective limits %.1f..%.1f C",minimum,maximum); return;
  }
  ESP_LOGI(TAG,"Debug K1 source=0x%02X age=%lu ms, target=%u, limits=%.1f..%.1f C",
           source,(unsigned long)(now-observed_at),unsigned(command.value),minimum,maximum);
  log_frame_("Debug K1 TX",command.frame.bytes.data(),command.frame.size);
  const uint32_t submit_at=now_ms();
  uint16_t latest=0; uint8_t latest_source=0; uint32_t latest_at=0;
  // Logging may block. Revalidate the evidence before admitting the write.
  if (!usb::mounted() || !usb::idle() || usb::pending_events() || usb::generation()!=transport_generation_ ||
      !session_.observed_k1(latest,latest_source,latest_at) || latest!=current || latest_source!=source ||
      latest_at!=observed_at || submit_at-latest_at>FRESH_MS ||
      !session_.begin_k1_variation(command,submit_at,minimum,maximum)) {
    zone_message(0, "Not sent. Connection or current setting changed; try again."); return;
  }
  if (!usb::submit(command.frame.bytes.data(),command.frame.size)) {
    session_.delivered(false,now_ms()); command_message_(command, "Not sent. Check the connection and try again.");
    ESP_LOGE(TAG,"Debug K1 USB submission refused; no retry");
  } else command_message_(command, "Request accepted. Waiting for delivery.");
  publish_diagnostics_(now_ms());
}
void AldesUSB::request_setpoint(uint8_t zone, float temperature) {
  user_activity_at_=now_ms();
  cancel_retry_for_user_(user_activity_at_);
  Command command; command.kind=CommandKind::SETPOINT; command.zone=zone;
  const unsigned limit_index=session_.report.air>=5 && session_.report.air<=8?2:0;
  float minimum=setpoint_limits_[limit_index], maximum=setpoint_limits_[limit_index+1];
  if (session_.pending() || ack_active_ || manual_tx_pending_ || acquisition_phase_) {
    unavailable_message_(command); session_.reject(); return;
  }
  if (zone < zones_.size() && session_.available(now_ms()) && session_.report.setpoints[zone] == 0) {
    session_.reject(); command_message_(command, "Not sent. Turn this thermostat on first."); ESP_LOGW(TAG, "Zone is individually off; restore it before changing the target"); return;
  }
  if (zone >= 6 || !zones_[zone].enabled || !setpoint_command(zone, temperature, command, minimum, maximum)) {
    session_.reject(); command_message_(command, "Not sent. Choose a valid temperature."); ESP_LOGW(TAG, "Invalid setpoint request (K1-K6, effective temperature limits, 0.5 C step only)"); return;
  }
  request_(command);
}
void AldesUSB::request_zone_mode(uint8_t zone, climate::ClimateMode mode) {
  user_activity_at_=now_ms();
  cancel_retry_for_user_(user_activity_at_);
  const auto now=now_ms();
  Command feedback; feedback.kind=CommandKind::SETPOINT; feedback.zone=zone;
  if (zone >= zones_.size() || !zones_[zone].enabled ||
      zones_[zone].climate == nullptr || !session_.available(now) || session_.pending()) {
    session_.reject(); unavailable_message_(feedback); ESP_LOGW(TAG, "Individual zone mode unavailable"); return;
  }
  const auto &report=session_.report; const uint16_t current=report.setpoints[zone];
  if (current != 0 && (current < 500 || current > 3500)) { session_.reject(); command_message_(feedback, "Not sent. Current temperature setting is unavailable."); return; }
  if (mode == climate::CLIMATE_MODE_OFF) {
    if (current == 0) { command_message_(feedback, "Already off. No change needed."); return; }
    Command command; if (zone_off_command(zone, command)) request_(command);
    return;
  }
  const bool heat=report.air>=1 && report.air<=4, cool=report.air>=5 && report.air<=8;
  if (!((mode == climate::CLIMATE_MODE_HEAT && heat) || (mode == climate::CLIMATE_MODE_COOL && cool))) {
    session_.reject(); command_message_(feedback, "Not sent. Use Global air mode to select heating or cooling."); ESP_LOGW(TAG, "Zone mode differs from global air mode"); return;
  }
  if (current != 0) { command_message_(feedback, "Already on. No change needed."); return; }
  const uint16_t remembered=zones_[zone].climate->remembered();
  if (!remembered) { session_.reject(); command_message_(feedback, "Not sent. No saved temperature; set one on the thermostat."); ESP_LOGW(TAG, "No confirmed zone target to restore"); return; }
  // request_setpoint applies normal current mode limits and the half-degree grid.
  const unsigned limit_index=session_.report.air>=5 && session_.report.air<=8?2:0;
  float minimum=setpoint_limits_[limit_index], maximum=setpoint_limits_[limit_index+1];

  Command command;
  if (!setpoint_command(zone, remembered/100.0f, command, minimum, maximum)) {
    session_.reject(); command_message_(feedback, "Not sent. Saved temperature is outside current limits."); ESP_LOGW(TAG, "Confirmed zone target cannot be restored within current limits"); return;
  }
  request_(command);
}
void AldesUSB::request_mode(bool ecs, uint8_t mode) {
  cancel_retry_for_user_(now_ms());
  Command command; command.kind=ecs?CommandKind::ECS:CommandKind::AIR;
  if ((ecs && (!model_aqua_ || ecs_ == nullptr)) || !(ecs ? ecs_command(mode, command) : air_command(mode, command))) {
    session_.reject(); command_message_(command, "Not sent. This mode is not available."); return;
  }
  request_(command);
}
void AldesUSB::request_vacation_clear() { request_(vacation_clear_command()); }
bool AldesUSB::writes_available_(uint32_t now) const {
  return allow_writes_ && persistence_ok_ && !shutting_down_ &&
      !restart_waiting_ && usb_reset_phase_ == USBResetPhase::IDLE && usb::mounted() &&
      !usb::reconnecting() && usb::idle() && !usb::pending_events() &&
      usb::generation() == transport_generation_ && session_.write_ready(now) &&
      !session_.pending() && !ack_active_ && !manual_tx_pending_ &&
      (!acquisition_phase_ || user_can_interrupt_acquisition_(now));
}
void AldesUSB::request_(const Command &command) {
  user_activity_at_=now_ms();
  cancel_retry_for_user_(user_activity_at_);
  const uint32_t now = now_ms();
  // Check live transport as well as session state; API requests can arrive between loops.
  if (!writes_available_(now) || !session_.begin(command, now)) {
    unavailable_message_(command); session_.reject(); ESP_LOGW(TAG, "Settings request rejected: writes disabled, stale, not ready, or busy"); return;
  }
  log_frame_("Settings TX",command.frame.bytes.data(),command.frame.size);
  if (!usb::submit(command.frame.bytes.data(), command.frame.size)) { session_.delivered(false, now); command_message_(command, "Not sent. Check the connection and try again."); }
  else {
    command_message_(command, "Request accepted. Waiting for delivery.");
    control_display_.begin(command);
    if (control_display_.active) { publish_(now); last_publish_ = now; }
  }
  ESP_LOGI(TAG, "Settings request kind=%u zone=%u value=%u: %s", unsigned(command.kind), command.zone + 1, command.value,
           command_status_name(session_.status));
  publish_diagnostics_(now);
}

void AldesUSB::publish_timestamp_(ObservedTextSensor *sensor, uint32_t raw) {
  if (sensor == nullptr) return;
  FatDateTime date{};
  if (time_source_ == nullptr || !decode_fat_datetime(raw, date)) { sensor->invalidate(); return; }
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
  const bool available = session_.available(now);
  const Report21 *r = available ? &session_.report : nullptr;
  Report21 display = session_.report;
  if (control_display_.active) control_display_.apply(display, available, session_.pending());
  published_available_ = available;
  for (size_t i = 0; i < 6; i++) {
    auto &z = zones_[i];
    float temperature = z.temperature != nullptr
        ? (z.temperature->has_state() ? z.temperature->state : NAN)
        : (r != nullptr && r->candidate_valid[i] ? r->candidates[i] / 100.0f : NAN);
    if (z.climate != nullptr) z.climate->observed(control_display_.affects_zone(i) ? &display : r, temperature);
    if (z.report_temperature != nullptr) {
      if (r != nullptr && r->candidate_valid[i]) publish_changed(z.report_temperature, r->candidates[i] / 100.0f);
      else z.report_temperature->invalidate();
    }
  }
  const Report21 *air_report = control_display_.active && control_display_.kind == CommandKind::AIR ? &display : r;
  const Report21 *ecs_report = control_display_.active && control_display_.kind == CommandKind::ECS ? &display : r;
  if (air_ != nullptr) { if (air_report != nullptr && air_report->air <= 8) air_->observed(size_t(air_report->air)); else air_->invalidate(); }
  if (ecs_ != nullptr) { if (ecs_report != nullptr && ecs_report->ecs <= 2) ecs_->observed(size_t(ecs_report->ecs)); else ecs_->invalidate(); }
  if (ecs_level_ != nullptr) {
    if (r != nullptr && r->ecs_level <= 100) publish_changed(ecs_level_, float(r->ecs_level));
    else ecs_level_->invalidate();
  }
  if (active_temperature_setback_ != nullptr) {
    if (r != nullptr) publish_changed(active_temperature_setback_, r->active_temperature_setback / 100.0f);
    else active_temperature_setback_->invalidate();
  }
  if (valve_routing_ != nullptr) {
    if (r == nullptr) valve_routing_->invalidate();
    else {
      static const char *const names[] = {"Initialization", "Domestic hot water", "Air", "Standby", "Safety standby", "Switching"};
      if (r->valve_routing < 6) publish_changed(valve_routing_, std::string(names[r->valve_routing]));
      else publish_changed(valve_routing_, std::string("Unknown (") + std::to_string(r->valve_routing) + ")");
    }
  }
  publish_timestamp_(pac_clock_, r != nullptr ? r->clock : 0);
  if(r) {publish_timestamp_(vacation_departure_,r->departure);publish_timestamp_(vacation_return_,r->return_date);}
  // The last real value is published once on termination, then normal freshness
  // rules resume. Retained observations do not make the protocol available.
  if (!session_.pending()) control_display_.active = false;
}
void AldesUSB::publish_diagnostics_(uint32_t now) {
  const auto stats = usb::stats();
  const float values[] = {session_.report_sequence ? session_.age(now) / 1000.0f : NAN, float(stats.rx_packets), float(framer_.valid),
      float(framer_.invalid + framer_.truncated), float(stats.rx_errors + stats.rearm_errors), float(stats.overflows),
      float(stats.get_lc), float(stats.set_lc), float(stats.set_cls), float(stats.send_break), float(session_.recovery_attempts),
      float(stats.device_descriptors), float(stats.configuration_descriptors), float(stats.string_descriptors),
      float(stats.trace_drops), float(stats.bus_resets), last_valid_ ? (now-last_valid_at_)/1000.0f : NAN,
      float(framer_.resynchronized_frames), float(framer_.invalid + framer_.truncated - framer_.resynchronized_frames),
      report_seen_[3]?(now-report_seen_at_[3])/1000.0f:NAN, report_seen_[4]?(now-report_seen_at_[4])/1000.0f:NAN};
  // Keep existing diagnostic indices (and HA identities); append the two new counters.
  const bool publish_ages = !ages_published_ || now - last_age_publish_ >= 10000;
  for (size_t i = 0; i < diagnostic_sensors_.size(); i++) {
    if ((i == 0 || i == 16 || i>=19) && !publish_ages) continue;
    if (diagnostic_sensors_[i] != nullptr) publish_changed(diagnostic_sensors_[i], values[i]);
  }
  if (publish_ages) { ages_published_ = true; last_age_publish_ = now; }
  const bool data = usb::mounted() && last_valid_ && now-last_valid_at_<=(session_.active_page==0x20 ? 100000U : protocol::FRESH_MS);
  const bool writable = writes_available_(now);
  published_writable_ = writable;
  const bool flags[] = {usb::mounted(), data, session_.pending(), session_.available(now), writable};
  for (size_t i = 0; i < diagnostic_binary_.size(); i++) if (diagnostic_binary_[i] != nullptr) publish_changed(diagnostic_binary_[i], flags[i]);
  const char *status = !persistence_ok_ ? "persistence_error_tx_disabled" :
      usb_reset_phase_ == USBResetPhase::FAILED ? "usb_reset_failed" :
      usb_reset_phase_ != USBResetPhase::IDLE ? "usb_resetting" :
      restart_waiting_ && usb_restarts_ >= 3 ? "usb_restart_budget_exhausted" : restart_waiting_ ? "usb_off_restart_pending" :
      usb::reconnecting() ? "usb_reconnecting" :
      !usb::mounted() ? "usb_not_mounted" :
      acquisition_suspended_ && !writable ? "acquisition_suspended" :
      return_journal_.phase ? "restoring_setpoint" :
      writable ? "ready" : session_.pending() ? command_status_name(session_.status) :
      (ack_active_ || manual_tx_pending_ || acquisition_phase_) ? "protocol_transaction" : session_.recovery_blocked ? "recovery_blocked" :
      session_.ready(now) ? (!allow_writes_ ? "ready_read_only" : "writes_unavailable") :
      session_.available(now) ? "waiting_three_reports" : "waiting_report21";
  if (diagnostic_text_[0] != nullptr) publish_changed(diagnostic_text_[0], std::string(status));
  if (diagnostic_text_[1] != nullptr) {
    char page[8]; std::snprintf(page, sizeof(page), "0x%02X", session_.active_page);
    publish_changed(diagnostic_text_[1], std::string(session_.active_page ? page : "none"));
  }
  if (diagnostic_text_[2] != nullptr) publish_changed(diagnostic_text_[2], std::string(command_status_name(session_.status)));
}
}  // namespace esphome::aldes_usb
