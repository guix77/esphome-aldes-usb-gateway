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
  if (session_.pending() || ack_active_ || manual_tx_pending_ || energy_phase_ || navigation_ != NavigationPhase::IDLE)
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
  t.set_visual_min_temperature(16); t.set_visual_max_temperature(30); t.set_visual_temperature_step(0.5f);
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
void RewriteSetpointButton::press_action() {
 parent_->request_rewrite24();
}
void ExperimentalK6Button::press_action() { parent_->request_experimental_k6(restore_); }
void ExperimentalK1Button::press_action() { parent_->request_experimental_k1(increase_); }
void PongButton::press_action() { parent_->user_message(parent_->request_ack(0x4A) ? "Connection check requested." : "Connection check: Not sent. Wait and try again."); }
void AckButton::press_action() { parent_->user_message(parent_->request_ack(page_) ? "Diagnostic request accepted." : "Diagnostic request: Not sent. Wait and try again."); }
void Page23Button::press_action() { parent_->user_message(parent_->request_page23() ? "Diagnostic request accepted." : "Diagnostic request: Not sent. Wait and try again."); }
void Page22Button::press_action() { parent_->user_message(parent_->request_page22() ? "Diagnostic request accepted." : "Diagnostic request: Not sent. Wait and try again."); }
void NavigationTestButton::press_action() { parent_->user_message(parent_->request_navigation_test() ? "Diagnostic request accepted." : "Diagnostic request: Not sent. Wait and try again."); }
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
void AldesUSB::setup() {
  user_message("Starting. Waiting for connection."); startup_message_ = true;
  session_.set_options(allow_writes_, automatic_recovery_);
  for (auto &zone : zones_) if (zone.enabled && zone.climate) zone.climate->init_memory();
  persistence_ok_ = load_budget_();
  if (!persistence_ok_) { session_.set_options(false, false); user_message("Storage error. Writes are disabled; check the gateway."); ESP_LOGE(TAG, "Recovery budget unavailable; all transmissions disabled"); }
  framer_.set_callback(frame_callback_, this);
  framer_.set_rejected_callback(rejected_callback_);
  if (!usb::start()) { user_message("Connection failed. Check the gateway and cable."); ESP_LOGE(TAG, "TinyUSB driver installation failed"); mark_failed(); return; }
  transport_generation_ = usb::generation();
  publish_(now_ms()); publish_diagnostics_(now_ms());
}
void AldesUSB::on_shutdown() {
  shutting_down_ = true; session_.transport_fault(); last_valid_=false; usb::stop();
  if (control_display_.active) publish_(now_ms());
}
void AldesUSB::dump_config() {
  ESP_LOGCONFIG(TAG, "Aldes USB: ConnectBox 0483:5740, native GPIO19/20, ESP-IDF");
  ESP_LOGCONFIG(TAG, "  Developer: %s; settings writes: %s; bounded recovery: %s", YESNO(developer_mode_),
                YESNO(allow_writes_), YESNO(automatic_recovery_));
  ESP_LOGCONFIG(TAG, "  Zone temperatures use the PAC report unless an external sensor is configured");
  ESP_LOGCONFIG(TAG, "  Reset USB stack: full esp_tinyusb cycle, 1 s off, 5 s manual cooldown");
  ESP_LOGCONFIG(TAG, "  USB enumeration tracing enabled; diagnostic Reconnect USB uses a 1 s soft detach");
}
void AldesUSB::navigation_fail_(const char *reason) {
  ESP_LOGE(TAG, "Navigation test failed: %s; automatic recovery suspended", reason);
  navigation_ = NavigationPhase::FAILED;
  session_.block_recovery();
}
bool AldesUSB::request_navigation_test() {
  const uint32_t now = now_ms();
  const bool permitted = developer_mode_ && !energy_phase_ && !ack_active_ && persistence_ok_ && !shutting_down_ && !restart_waiting_ &&
      usb_reset_phase_ == USBResetPhase::IDLE && navigation_ == NavigationPhase::IDLE && !manual_tx_pending_ &&
      !session_.pending() && session_.ready(now) && usb::idle() && !usb::pending_events() &&
      usb::generation() == transport_generation_ && !page21_attempted_;
  if (!permitted) { ESP_LOGW(TAG, "Advance report 21 refused: developer=%u writes=%u persistence=%u shutdown=%u restart=%u reset_idle=%u nav_idle=%u tx_idle=%u session_idle=%u ready21=%u usb_idle=%u events=%u generation=%u repeated=%u", developer_mode_, allow_writes_, persistence_ok_, shutting_down_, restart_waiting_, usb_reset_phase_ == USBResetPhase::IDLE, navigation_ == NavigationPhase::IDLE, !manual_tx_pending_, !session_.pending(), session_.ready(now), usb::idle(), usb::pending_events(), usb::generation() == transport_generation_, page21_attempted_); return false; }
  static const uint8_t command[] = {0xFD,0xFA,0x08,0xFF,0x41,0x21,0xFE,0xA2};
  page21_attempted_ = true; manual_hold_ = true; navigation_ = NavigationPhase::TX21; navigation_at_ = now; navigation_reports_ = 0;
  if (!usb::submit(command, sizeof(command))) { navigation_fail_("submission 41/21 refused"); return false; }
  ESP_LOGI(TAG, "Navigation TX FD FA 08 FF 41 21 FE A2 submitted"); return true;
}
bool AldesUSB::request_page22() {
  const uint32_t now=now_ms();
  const bool permitted=developer_mode_&&!energy_phase_&&persistence_ok_&&!shutting_down_&&!restart_waiting_&&usb_reset_phase_==USBResetPhase::IDLE&&navigation_==NavigationPhase::IDLE&&!ack_active_&&!page22_attempted_&&!manual_tx_pending_&&!session_.pending()&&page22_valid_&&session_.active_page==0x22&&now-page22_at_<=protocol::FRESH_MS&&usb::idle()&&!usb::pending_events()&&usb::generation()==transport_generation_;
  if(!permitted){ESP_LOGW(TAG,"Advance report 22 refused: developer=%u writes=%u persistence=%u shutdown=%u restart=%u reset_idle=%u nav_idle=%u repeated=%u pending=%u session_pending=%u valid=%u active=%02X fresh=%u usb_idle=%u events=%u generation=%u recovery_blocked=%u",developer_mode_,allow_writes_,persistence_ok_,shutting_down_,restart_waiting_,usb_reset_phase_==USBResetPhase::IDLE,navigation_==NavigationPhase::IDLE,page22_attempted_,manual_tx_pending_,session_.pending(),page22_valid_,session_.active_page,now-page22_at_<=protocol::FRESH_MS,usb::idle(),usb::pending_events(),usb::generation()==transport_generation_,session_.recovery_blocked);return false;}
  static const uint8_t command[]={0xFD,0xFA,0x08,0xFF,0x42,0x22,0xFE,0xA0};page22_attempted_=true;manual_hold_=true;manual_tx_pending_=true;manual_tx_at_=now;session_.block_recovery();
  if(!usb::submit(command,sizeof(command))){manual_tx_pending_=false;ESP_LOGE(TAG,"Advance 22 submission failed; no retry");return false;}ESP_LOGI(TAG,"Page22 TX FD FA 08 FF 42 22 FE A0 submitted; no automatic follow-up");return true;
}
bool AldesUSB::request_page23() {
 const uint32_t now=now_ms();const bool permitted=developer_mode_&&!energy_phase_&&persistence_ok_&&!shutting_down_&&!restart_waiting_&&usb_reset_phase_==USBResetPhase::IDLE&&navigation_==NavigationPhase::IDLE&&!ack_active_&&!page23_attempted_&&!manual_tx_pending_&&!session_.pending()&&page23_valid_&&session_.active_page==0x23&&now-page23_at_<=protocol::FRESH_MS&&usb::idle()&&!usb::pending_events()&&usb::generation()==transport_generation_;
 if(!permitted){ESP_LOGW(TAG,"Advance report 23 refused: developer=%u writes=%u persistence=%u shutdown=%u restart=%u reset_idle=%u nav_idle=%u repeated=%u pending=%u session_pending=%u valid=%u active=%02X fresh=%u usb_idle=%u events=%u generation=%u recovery_blocked=%u",developer_mode_,allow_writes_,persistence_ok_,shutting_down_,restart_waiting_,usb_reset_phase_==USBResetPhase::IDLE,navigation_==NavigationPhase::IDLE,page23_attempted_,manual_tx_pending_,session_.pending(),page23_valid_,session_.active_page,now-page23_at_<=protocol::FRESH_MS,usb::idle(),usb::pending_events(),usb::generation()==transport_generation_,session_.recovery_blocked);return false;}
 static const uint8_t command[]={0xFD,0xFA,0x08,0xFF,0x43,0x23,0xFE,0x9E};page23_attempted_=true;manual_hold_=true;manual_tx_pending_=true;manual_tx_at_=now;session_.block_recovery();if(!usb::submit(command,sizeof(command))){manual_tx_pending_=false;ESP_LOGE(TAG,"Advance 23 submission failed; no retry");return false;}ESP_LOGI(TAG,"Page23 TX FD FA 08 FF 43 23 FE 9E submitted; no automatic follow-up");return true;
}
bool AldesUSB::request_ack(uint8_t page, bool periodic) {
 const uint32_t now=now_ms();
 if ((energy_phase_ && !periodic) || ((page<0x20 || page>0x28) && page!=0x4A) || (page==0x4A && (!ping_valid_ || session_.active_page!=0x4A)) || (!developer_mode_ && !periodic) || !persistence_ok_ || shutting_down_ || restart_waiting_ || usb_reset_phase_!=USBResetPhase::IDLE || navigation_!=NavigationPhase::IDLE || ack_active_ || manual_tx_pending_ || session_.pending() || !last_valid_ || session_.active_page==0 || now-last_valid_at_>protocol::FRESH_MS || !usb::idle() || usb::pending_events() || usb::generation()!=transport_generation_ || (ack_used_ && now-ack_last_<5000)) {
  if (page==0x4A && !ping_valid_) ESP_LOGW(TAG,"Pong refused: active frame is not the exact valid Ping");
  ESP_LOGW(TAG,"ACK refused page=%02X developer=%u writes=%u persistence=%u shutdown=%u restart=%u reset_idle=%u nav_idle=%u active_tx=%u pending=%u session_pending=%u active_page=%02X fresh=%u usb_idle=%u events=%u generation=%u cooldown=%u",page,developer_mode_,allow_writes_,persistence_ok_,shutting_down_,restart_waiting_,usb_reset_phase_==USBResetPhase::IDLE,navigation_==NavigationPhase::IDLE,ack_active_,manual_tx_pending_,session_.pending(),session_.active_page,last_valid_ && now-last_valid_at_<=protocol::FRESH_MS,usb::idle(),usb::pending_events(),usb::generation()==transport_generation_,ack_used_ && now-ack_last_<5000); return false;
 }
 uint8_t command[]={0xFD,0xFA,0x08,0xFF,uint8_t(page+0x20),page,0xFE,0};
 const size_t command_size = page==0x4A ? 7 : 8;
 if(page==0x4A) { const uint8_t pong[]={0xFD,0xFA,0x07,0xFF,0x13,0xFE,0xF2}; std::copy(pong,pong+7,command); } else protocol::seal(command,8);
 ack_active_=true; ack_delivered_=false; ack_page_=page; ack_at_=now; ack_last_=now; ack_used_=true; manual_hold_=true; manual_tx_pending_=true; manual_tx_at_=now; session_.block_recovery();
 if(page==0x4A) ESP_LOGI(TAG,"PONG TX FD FA 07 FF 13 FE F2 active=0x%02X",session_.active_page);
 else ESP_LOGI(TAG,"ACK TX %02X %02X %02X %02X %02X %02X %02X %02X active=0x%02X",command[0],command[1],command[2],command[3],command[4],command[5],command[6],command[7],session_.active_page);
 if(!usb::submit(command,command_size)){manual_tx_pending_=false;ack_active_=false;ESP_LOGE(TAG,"ACK submission failed; no retry");return false;} return true;
}
bool AldesUSB::request_usb_reconnect() {
  if (ack_active_ || manual_tx_pending_ || navigation_ != NavigationPhase::IDLE || !developer_mode_ || energy_phase_ || shutting_down_ || restart_waiting_ ||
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
  if (ack_active_ || manual_tx_pending_ || navigation_ != NavigationPhase::IDLE || !developer_mode_ || energy_phase_ || shutting_down_ || restart_waiting_ ||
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
          ESP_LOGI(TAG, "ENUM @%lu GET_DESCRIPTOR %s type=0x%02X index=%u langid=0x%04X length=%u", at, type,
                   trace.value >> 8, trace.value & 0xFF, trace.index, trace.length);
        } else {
          ESP_LOGI(TAG, "CTRL @%lu SETUP bmRequestType=0x%02X bRequest=0x%02X wValue=0x%04X wIndex=0x%04X wLength=%u",
                   at, trace.request_type, trace.request, trace.value, trace.index, trace.length);
        }
        break;
      case usb::TraceKind::IRQ_REGISTERED: ESP_LOGI(TAG, "EP0 USB IRQ observer registered"); break;
      case usb::TraceKind::IRQ_REGISTER_FAILED: ESP_LOGW(TAG, "EP0 USB IRQ registration failed"); break;
      case usb::TraceKind::CLASS_RESET: ESP_LOGI(TAG, "BUS @%lu class reset callback", at); break;
      case usb::TraceKind::EP0_LIMIT: ESP_LOGI(TAG, "EP0 @%lu IRQ trace limit reached (32); bus/reset snapshots continue", at); break;
      case usb::TraceKind::EP0_IRQ:
      case usb::TraceKind::EP0_AFTER_RESET:
      case usb::TraceKind::EP0_POLL: {
        const auto &s = trace.ep0;
        const char *stage = trace.kind == usb::TraceKind::EP0_IRQ ? "irq-before" :
                            trace.kind == usb::TraceKind::EP0_AFTER_RESET ? "reset-after" : "poll";
        ESP_LOGI(TAG, "EP0 @%lu %s reset=%lu +%ums active=%08lX GINT=%08lX/%08lX DAINT=%08lX/%08lX",
                 at, stage, (unsigned long) s.reset_id, trace.value, (unsigned long) s.active,
                 (unsigned long) s.gintsts, (unsigned long) s.gintmsk, (unsigned long) s.daint, (unsigned long) s.daintmsk);
        if (s.active & (1U << 4))
          ESP_LOGI(TAG, "FIFO @%lu RXFLVL GRXSTSR=%08lX ep=%lu bytes=%lu pktsts=%lu (non-popping peek)", at,
                   (unsigned long) s.rx_status, (unsigned long) (s.rx_status & 15U),
                   (unsigned long) ((s.rx_status >> 4) & 0x7FFU), (unsigned long) ((s.rx_status >> 17) & 15U));
        ESP_LOGI(TAG, "EP0 @%lu OUT ctl=%08lX int=%08lX size=%08lX dma=%08lX mask=%08lX",
                 at, (unsigned long) s.out_ctl, (unsigned long) s.out_int, (unsigned long) s.out_size,
                 (unsigned long) s.out_dma, (unsigned long) s.doepmsk);
        ESP_LOGI(TAG, "EP0 @%lu IN ctl=%08lX int=%08lX size=%08lX dma=%08lX mask=%08lX",
                 at, (unsigned long) s.in_ctl, (unsigned long) s.in_int, (unsigned long) s.in_size,
                 (unsigned long) s.in_dma, (unsigned long) s.diepmsk);
        ESP_LOGI(TAG, "EP0 @%lu core=%08lX hw=%08lX AHB=%08lX USB=%08lX DCFG=%08lX DCTL=%08lX DSTS=%08lX",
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
void AldesUSB::rejected_callback_(void *context, const uint8_t *data, size_t size, const char *reason) {
  auto *self = static_cast<AldesUSB *>(context);
  if (!self->raw_logging_) return;
  ESP_LOGW(TAG, "Rejected RX: %s; captured=%u", reason, unsigned(size));
  for (size_t offset = 0; offset < size; offset += 32) {
    char line[97]{};
    const size_t count = std::min(size_t(32), size - offset);
    for (size_t i = 0; i < count; i++) std::snprintf(line + i * 3, 4, "%02X ", data[offset+i]);
    ESP_LOGW(TAG, "Rejected RX +%03u: %s", unsigned(offset), line);
  }
}
void AldesUSB::frame_callback_(void *context, const Frame &frame) { static_cast<AldesUSB *>(context)->on_frame_(frame); }
void AldesUSB::on_frame_(const Frame &frame) {
  protocol::Secondary secondary;
  if(protocol::decode_secondary(frame,model_aqua_,secondary)) {
    if(secondary.page==0x22){for(unsigned i=0;i<4;i++)setpoint_limits_[i]=float(secondary.values[i]);limits_seen_=true;limits_at_=frame_at_;}
    const unsigned base=secondary.page==0x20?0:secondary.page==0x22?2:secondary.page==0x24?6:12;
    for(unsigned i=0;i<secondary.count;i++) {
      const unsigned index = secondary.page==0x22 && i>=4 ? 20+i-4 : secondary.page==0x24 && i==secondary.count-1 ? 22 : secondary.page==0x24 && !model_aqua_ && i>=3 ? 23+i-3 : base+i;
      secondary_at_[index]=frame_at_; secondary_seen_[index]=true;
      const double value=secondary.values[i];
      if((secondary.page==0x24 && index!=27 && value==-40) || !std::isfinite(value)) { if(secondary_sensors_[index]) secondary_sensors_[index]->invalidate(); }
      else publish_changed(secondary_sensors_[index],float(value));
    }
  }
  protocol::Schedule23 schedule;
  if(protocol::decode23(frame,schedule)) for(unsigned program=0;program<4;program++) {
    std::string state;
    for(unsigned day=0;day<7;day++){char row[32];std::snprintf(row,sizeof(row),"%s%06lX",day?" ":"",(unsigned long)(schedule.days[program][day]&0xFFFFFF));state+=row;}
    publish_changed(secondary_texts_[program],state);
    if (program_schedules_[program] != nullptr)
      publish_changed(program_schedules_[program], format_schedule(schedule.days[program], program >= 2));
  }
  Report21 checked{};
  if (frame.opcode() == 0x21 && !decode21(frame, checked))
    rejected_callback_(this, frame.bytes.data(), frame.size, "invalid report21 length or signature");
  static const uint8_t ping[]={0xFA,0xFD,0x07,0xFF,0x4A,0xFE,0xBB};
  ping_valid_ = frame.size == sizeof(ping) && std::memcmp(frame.bytes.data(),ping,sizeof(ping)) == 0;
  last_valid_ = frame.opcode() != 0x21 || decode21(frame, checked);
  if (last_valid_) last_valid_at_ = frame_at_;
  if (ack_active_ && ack_delivered_ && last_valid_) { ack_rx_page_=frame.opcode(); ESP_LOGI(TAG,"ACK %02X response page=%02X elapsed=%lu ms",ack_page_,ack_rx_page_,(unsigned long)(frame_at_-ack_at_)); ack_active_=false; ESP_LOGI(TAG,"ACK experiment completed on page=%02X",ack_rx_page_); }
  const uint8_t previous_page = session_.active_page;
  const auto before_status=session_.status;
  const auto before_sequence = session_.report_sequence;
  session_.observe(frame, frame_at_);
  if (frame.opcode() == 0x21 && !last_valid_) {
    recovering_message_ = true; user_message("Connection problem. Waiting for recovery checks.");
  }
  if (session_.report_sequence != before_sequence) {
    if (recovering_message_) recovery_message_();
    else if (startup_message_ && session_.write_ready(frame_at_)) user_message(allow_writes_ ? "Connected. Ready." : "Connected. Read-only mode.");
  }
  update_transaction_message_(before_status);
  if (session_.report_sequence != before_sequence) {
    control_display_.observe(session_.report);
    if (session_.report.air <= 8) for (size_t i=0;i<zones_.size();i++) {
      if (zones_[i].enabled && zones_[i].climate &&
          !(session_.pending() && session_.command().kind == CommandKind::SETPOINT && session_.command().zone == i))
        zones_[i].climate->remember(session_.report.setpoints[i]);
    }
  }
  if (rewrite24_active_ && before_status == CommandStatus::AWAITING_READBACK && session_.report_sequence != before_sequence) {
    ESP_LOGI(TAG, "Experimental write post-delivery 21: K%u=%u requested=%u; %s", unsigned(session_.command().zone + 1), unsigned(session_.report.setpoints[session_.command().zone]),
             unsigned(session_.command().value), session_.status == CommandStatus::CONFIRMED ? "matching observation" : session_.pending() ? "mismatch; awaiting readback" : "readback deadline elapsed");
  }
  if(before_status!=session_.status && session_.status==protocol::CommandStatus::CONFIRMED) ESP_LOGI(TAG,"Settings confirmed by new matching report21 (USB completion alone was not sufficient)");
  if (previous_page != frame.opcode()) {
    page21_attempted_ = false; page22_attempted_ = false; page23_attempted_ = false;
  }
  if (manual_hold_ && !ack_active_ && navigation_ == NavigationPhase::IDLE && !manual_tx_pending_ && session_.ready(frame_at_))
    manual_hold_ = false;
  page22_valid_ = frame.opcode() == 0x22 && frame.size == 112;
  if (page22_valid_) page22_at_ = frame_at_;
  page23_valid_ = frame.opcode() == 0x23 && frame.size == 119;
  if (page23_valid_) page23_at_ = frame_at_;
  if (navigation_ != NavigationPhase::IDLE && navigation_ != NavigationPhase::FAILED) {
    ESP_LOGI(TAG, "Navigation RX page=0x%02X length=%u", frame.opcode(), unsigned(frame.size));
    if (navigation_ == NavigationPhase::HELLO && frame.opcode() == 0x20) {
      static const uint8_t command[] = {0xFD,0xFA,0x08,0xFF,0x40,0x20,0xFE,0xA4};
      if (!usb::idle() || usb::pending_events() || !usb::submit(command, sizeof(command))) navigation_fail_("submission 40/20 refused");
      else { navigation_ = NavigationPhase::TX20; navigation_at_ = frame_at_; ESP_LOGI(TAG, "Navigation TX FD FA 08 FF 40 20 FE A4 submitted"); }
    } else if ((navigation_ == NavigationPhase::TX21 || navigation_ == NavigationPhase::HELLO) && frame.opcode() == 0x22 && frame.size == 112) {
      navigation_ = NavigationPhase::IDLE; session_.block_recovery(); ESP_LOGI(TAG, "Advance 21 succeeded directly: valid 22 received; no 40/20 sent");
    } else if (navigation_ == NavigationPhase::REPORTS && frame.opcode() == 0x22 && frame.size == 112) {
      navigation_ = NavigationPhase::IDLE; session_.block_recovery();
      ESP_LOGI(TAG, "Navigation succeeded: valid 22 received; automatic recovery suspended");
    } else if (navigation_ == NavigationPhase::REPORTS && frame.opcode() == 0x21 && decode21(frame, checked)) {
      navigation_ = NavigationPhase::IDLE; manual_hold_ = false; ESP_LOGI(TAG, "Navigation test succeeded: valid 21 received");
    } else if (navigation_ == NavigationPhase::REPORTS && frame.opcode() == 0x20) {
      navigation_reports_ = 0;
    } else if ((navigation_ == NavigationPhase::HELLO || navigation_ == NavigationPhase::REPORTS) &&
               frame.opcode() >= 0x20 && frame.opcode() <= 0x28 &&
               !(navigation_ == NavigationPhase::HELLO && frame.opcode() == 0x21)) {
      navigation_ = NavigationPhase::IDLE; session_.block_recovery();
      ESP_LOGI(TAG, "Navigation completed on valid report 0x%02X", frame.opcode());
    }
  }
  ESP_LOGD(TAG, "RX page=0x%02X length=%u valid; reports21=%lu", frame.opcode(), frame.size,
           static_cast<unsigned long>(session_.report_sequence));
  if (raw_logging_ || rewrite24_active_) {
    // Bounded hex dump on the ESPHome loop only; never required for operation.
    char line[3 * 32 + 1];
    for (size_t offset = 0; offset < frame.size; offset += 32) {
      size_t count = std::min(size_t(32), size_t(frame.size) - offset);
      for (size_t i = 0; i < count; i++) std::snprintf(line + i * 3, 4, "%02X ", frame.bytes[offset + i]);
      line[count * 3] = 0;
      ESP_LOGD(TAG, "RAW RX +%03u: %s", unsigned(offset), line);
    }
  }
}
void AldesUSB::cancel_transport_(uint32_t now) {
  const auto before = session_.status;
  session_.transport_fault(); last_valid_=false; session_.set_mounted(false); last_valid_=false; framer_.reset();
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
    session_.set_mounted(false); last_valid_=false; framer_.reset();
  }
  session_.set_mounted(usb::mounted());
  if (connection_seen_ && !usb::mounted()) {
    recovering_message_ = true;
    if (!was_pending) user_message("Connection lost. Check the gateway and cable.");
    connection_seen_ = false;
  } else if (usb::mounted()) connection_seen_ = true;
  if (!usb::mounted()) { last_valid_=false; if (ack_active_) { ack_active_=false; ESP_LOGE(TAG,"ACK experiment interrupted by USB disconnect; no retry"); } }
  if (manual_tx_pending_ && !usb::mounted()) {
    manual_tx_pending_ = false; ESP_LOGE(TAG, "Manual page-control USB disconnected; delivery unknown, no retry");
    cancel_transport_(now);
  }
  if (navigation_ != NavigationPhase::IDLE && navigation_ != NavigationPhase::FAILED && !usb::mounted()) {
    const bool tx = navigation_ == NavigationPhase::TX21 || navigation_ == NavigationPhase::TX20;
    navigation_fail_("USB disconnected");
    if (tx) cancel_transport_(now);
  }
  if (was_pending && session_.status == CommandStatus::DELIVERY_UNKNOWN) {
    // Suspend/cable removal may not reset the controller. Remove a previously
    // armed IN packet now, so a later host resume cannot deliver an old request.
    cancel_transport_(now);
  }
  const auto stats = usb::stats();
  const uint32_t errors = stats.rx_errors + stats.rearm_errors;
  if (stats.overflows != seen_overflows_ || errors != seen_errors_) {
    recovering_message_ = true; if (!session_.pending()) user_message("Connection problem. Waiting for recovery checks.");
    seen_overflows_ = stats.overflows; seen_errors_ = errors;
    if (manual_tx_pending_) { manual_tx_pending_ = false; ESP_LOGE(TAG, "Manual page-control receive gap; delivery unknown, no retry"); cancel_transport_(now); }
    if (navigation_ != NavigationPhase::IDLE) navigation_fail_("USB receive gap");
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
        recovering_message_ = true; if (!session_.pending()) user_message("Connection problem. Waiting for recovery checks.");
        if (manual_tx_pending_) { manual_tx_pending_ = false; ESP_LOGE(TAG, "Manual page-control invalid frame; delivery unknown, no retry"); cancel_transport_(now); }
        if (navigation_ != NavigationPhase::IDLE) navigation_fail_("invalid or incomplete frame");
        const auto before = session_.status;
        const bool single_checksum = framer_.checksum_errors - old_checksums == 1 &&
            framer_.invalid + framer_.truncated - failures == 1;
        session_.application_rx_fault(single_checksum); last_valid_=false;
        ESP_LOGW(TAG, "Application RX framing rejected: command %s -> %s; RX packet size=%u at=%lu; no replay",
                 command_status_name(before), command_status_name(session_.status), unsigned(event.size), (unsigned long)event.at);
        if (raw_logging_) {
          for (size_t offset=0; offset<event.size; offset+=32) {
            char line[97]{}; const auto count=std::min(size_t(32),size_t(event.size)-offset);
            for(size_t i=0;i<count;i++) std::snprintf(line+i*3,4,"%02X ",event.data[offset+i]);
            ESP_LOGW(TAG,"Trigger RX packet +%03u: %s",unsigned(offset),line);
          }
        }
        if (session_.status == CommandStatus::DELIVERY_UNKNOWN) { ESP_LOGW(TAG,"USB stop reason: framing before delivery confirmation"); cancel_transport_(now); break; }
      }
    } else if (event.kind == usb::EventKind::RESET) {
      if (manual_tx_pending_) { manual_tx_pending_ = false; ack_active_=false; ESP_LOGE(TAG, "Manual page-control USB reset; delivery unknown, no retry"); }
      if (navigation_ != NavigationPhase::IDLE) navigation_fail_("USB reset");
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
          ESP_LOGI(TAG, "ACK %02X USB delivery confirmed after %lu ms", ack_page_,
                   (unsigned long) (event.at - ack_at_));
        } else {
          ESP_LOGI(TAG, "Manual page-control USB delivery confirmed; awaiting observation only");
        }
      }
      else if (navigation_ == NavigationPhase::TX21 || navigation_ == NavigationPhase::TX20) {
        ESP_LOGI(TAG, "Navigation USB delivery confirmed");
        navigation_ = navigation_ == NavigationPhase::TX21 ? NavigationPhase::HELLO : NavigationPhase::REPORTS;
        navigation_at_ = event.at;
      } else {
        const auto previous = session_.status;
        session_.delivered(true, event.at);
        if (previous == CommandStatus::USB_PENDING && session_.status == CommandStatus::AWAITING_READBACK)
          command_message_(session_.command(), "Sent. Waiting for confirmation.");
        ESP_LOGI(TAG, "Session USB delivery complete; result: %s", command_status_name(session_.status));
      }
    } else if (event.kind == usb::EventKind::TX_FAILED || event.kind == usb::EventKind::RX_ERROR) {
      if (manual_tx_pending_) { manual_tx_pending_ = false; ack_active_=false; ESP_LOGE(TAG, "Manual page-control USB failure; no retry"); }
      if (navigation_ != NavigationPhase::IDLE) navigation_fail_("USB transfer failed");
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
  if (ack_active_ && now-ack_at_ >= 180000) { ack_active_=false; ESP_LOGW(TAG,"ACK experiment timed out without complete result; no retry"); }
  if (session_.usb_timed_out(now)) { ESP_LOGW(TAG,"USB stop reason: pending TX deadline"); cancel_transport_(now); }
  if (navigation_ != NavigationPhase::IDLE && navigation_ != NavigationPhase::FAILED &&
      now - navigation_at_ >= ((navigation_ == NavigationPhase::TX21 || navigation_ == NavigationPhase::TX20) ? 90000U : 180000U)) {
    const bool tx = navigation_ == NavigationPhase::TX21 || navigation_ == NavigationPhase::TX20;
    navigation_fail_("timeout; no retry");
    if (tx) cancel_transport_(now);
  }
  // Optional bounded consumption acquisition; never enters technical page 24.
  if(energy_interval_ && !energy_phase_ && now-energy_last_>=energy_interval_ && session_.ready(now) && !ack_active_ && !manual_tx_pending_ && !session_.pending() && navigation_ == NavigationPhase::IDLE && !manual_hold_) {
    energy_last_=now;
    if(request_ack(0x25,true)){energy_phase_=1;energy_started_=now;}
  }
  if(energy_phase_ && !ack_active_ && !manual_tx_pending_) {
    if(energy_phase_==1 && session_.active_page==0x26 && now-ack_last_>=5000) {
      if(request_ack(0x26,true)) energy_phase_=2;
      else {energy_phase_=0;ESP_LOGW(TAG,"Energy cycle stopped: return command refused");}
    } else if(energy_phase_==2 && session_.available(now)){energy_phase_=0;ESP_LOGI(TAG,"Energy cycle returned to a fresh 21 report");}
    else if(session_.active_page!=0x21 && session_.active_page!=0x26){energy_phase_=0;ESP_LOGW(TAG,"Energy cycle stopped on unexpected page");}
  }
  if(energy_phase_ && now-energy_started_>=180000){energy_phase_=0;ESP_LOGW(TAG,"Energy cycle deadline exceeded; no retry");}
  for(unsigned i=0;i<secondary_sensors_.size();i++) if(secondary_seen_[i] && now-secondary_at_[i]>86400000U && secondary_sensors_[i]) secondary_sensors_[i]->invalidate();
  // Publish the terminal readback/rollback before recovery can replace command().
  if (control_display_.active && !session_.pending()) {
    if (session_.available(now) && session_.report.air <= 8 && control_display_.kind == CommandKind::SETPOINT &&
        control_display_.zone < zones_.size() && zones_[control_display_.zone].climate != nullptr)
      zones_[control_display_.zone].climate->remember(session_.report.setpoints[control_display_.zone]);
    publish_(now); last_publish_ = now;
  }
  if (rewrite24_active_ && !session_.pending()) {
    ESP_LOGI(TAG, "Experimental write terminal result: %s; matching readback does not prove causation", command_status_name(session_.status));
    rewrite24_active_ = false;
  }
  Command recovery;
  if (!energy_phase_ && !manual_hold_ && !ack_active_ && navigation_ == NavigationPhase::IDLE && !usb::reconnecting() && persistence_ok_ && session_.next_recovery(recovery, now)) {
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
  if (now - last_diagnostics_ >= 1000) { publish_diagnostics_(now); last_diagnostics_ = now; }
}
void AldesUSB::request_rewrite24() {
  const uint32_t now = now_ms();
  uint16_t k1 = 0; Command command;
  if (!developer_mode_ || !allow_writes_ || !zones_[0].enabled || !persistence_ok_ || shutting_down_ ||
      restart_waiting_ || usb_reset_phase_ != USBResetPhase::IDLE || !usb::mounted() || usb::reconnecting() ||
      !usb::idle() || usb::pending_events() || usb::generation() != transport_generation_ ||
      session_.pending() || ack_active_ || manual_tx_pending_ || energy_phase_ || navigation_ != NavigationPhase::IDLE ||
      !session_.report24_k1(now, k1) || !setpoint_command(0, k1 / 100.0f, command)) {
    zone_message(0, "Not sent. Check connection and current settings."); ESP_LOGW(TAG, "Rewrite24 refused: disabled, busy, stale/invalid 24, or K1 outside write limits"); return;
  }
  if (!session_.begin_rewrite24(command, now)) { zone_message(0, "Not sent. Wait and try again."); ESP_LOGW(TAG, "Rewrite24 refused by session"); return; }
  // Recheck transport immediately before submission; never replay on failure.
  if (!usb::mounted() || !usb::idle() || usb::pending_events() || usb::generation() != transport_generation_) {
    session_.delivered(false, now_ms()); command_message_(command, "Not sent. Check the connection and try again."); publish_diagnostics_(now_ms()); return;
  }
  ESP_LOGW(TAG, "Rewrite24 K1=%u centidegrees from 24 age=%lu ms; unchanged settings are not fully proven", unsigned(k1), (unsigned long)session_.report24_age(now));
  for (size_t offset=0; offset<command.frame.size; offset+=32) {
    char line[97]{};const auto count=std::min(size_t(32),size_t(command.frame.size)-offset);
    for(size_t i=0;i<count;i++) std::snprintf(line+i*3,4,"%02X ",command.frame.bytes[offset+i]);
    ESP_LOGI(TAG,"Rewrite24 TX +%03u: %s",unsigned(offset),line);
  }
  uint16_t latest = 0;
  if (!session_.report24_k1(now_ms(), latest) || latest != k1 || !usb::mounted() || !usb::idle() ||
      usb::pending_events() || usb::generation() != transport_generation_) {
    ESP_LOGW(TAG, "Rewrite24 refused before submission: evidence or transport changed; no frame sent");
    session_.delivered(false, now_ms()); command_message_(command, "Not sent. Check the connection and try again."); publish_diagnostics_(now_ms()); return;
  }
  rewrite24_active_ = true;
  if (!usb::submit(command.frame.bytes.data(), command.frame.size)) {
    ESP_LOGE(TAG, "Rewrite24 USB submission refused; no retry");
    session_.delivered(false, now_ms()); command_message_(command, "Not sent. Check the connection and try again."); rewrite24_active_ = false;
  } else { command_message_(command, "Request accepted. Waiting for delivery."); ESP_LOGI(TAG, "Rewrite24 submitted: awaiting USB delivery"); }
  publish_diagnostics_(now_ms());
}
void AldesUSB::request_experimental_k6(bool restore) {
  const uint32_t now = now_ms();
  const Command command = experimental_k6_command(restore);
  if (!developer_mode_ || !allow_writes_ || zones_[5].enabled || !persistence_ok_ || shutting_down_ ||
      restart_waiting_ || usb_reset_phase_ != USBResetPhase::IDLE || !usb::mounted() || usb::reconnecting() ||
      !usb::idle() || usb::pending_events() || usb::generation() != transport_generation_ ||
      session_.pending() || ack_active_ || manual_tx_pending_ || energy_phase_ || navigation_ != NavigationPhase::IDLE) {
    zone_message(5, "Not sent. Check connection and configuration."); ESP_LOGW(TAG, "Experimental K6 refused: disabled, K6 configured, busy or transport unavailable"); return;
  }
  if (!session_.begin_experimental_k6(command, now)) { zone_message(5, "Not sent. Waiting for current system data."); ESP_LOGW(TAG, "Experimental K6 refused: fresh valid 21 or 24 required"); return; }
  ESP_LOGW(TAG, "Experimental K6 requested=%u from page=%02X; unused physical zone is not proven", unsigned(command.value), unsigned(session_.active_page));
  for (size_t offset = 0; offset < command.frame.size; offset += 32) {
    char line[97]{}; const auto count = std::min(size_t(32), size_t(command.frame.size) - offset);
    for (size_t i = 0; i < count; i++) std::snprintf(line + i * 3, 4, "%02X ", command.frame.bytes[offset + i]);
    ESP_LOGI(TAG, "Experimental K6 TX +%03u: %s", unsigned(offset), line);
  }
  if (!usb::mounted() || !usb::idle() || usb::pending_events() || usb::generation() != transport_generation_ ||
      !(session_.available(now_ms()) || (session_.active_page == 0x24 && session_.report24_age(now_ms()) <= FRESH_MS))) {
    ESP_LOGW(TAG, "Experimental K6 refused before submission: evidence or transport changed; no frame sent");
    session_.delivered(false, now_ms()); command_message_(command, "Not sent. Check the connection and try again."); publish_diagnostics_(now_ms()); return;
  }
  rewrite24_active_ = true;
  if (!usb::submit(command.frame.bytes.data(), command.frame.size)) {
    ESP_LOGE(TAG, "Experimental K6 USB submission refused; no retry");
    session_.delivered(false, now_ms()); command_message_(command, "Not sent. Check the connection and try again."); rewrite24_active_ = false;
  } else { command_message_(command, "Request accepted. Waiting for delivery."); ESP_LOGI(TAG, "Experimental K6 submitted: awaiting USB delivery"); }
  publish_diagnostics_(now_ms());
}
void AldesUSB::request_experimental_k1(bool increase) {
  const uint32_t now = now_ms(); uint16_t current; uint8_t source; uint32_t observed_at; Command command;
  if (!session_.experimental_k1_value(current, source, observed_at)) {
    zone_message(0, "Not sent. Waiting for a temperature setting."); ESP_LOGW(TAG, "Experimental K1 refused: no valid K1 observation from 21 or 24 since startup"); return;
  }
  if (shutting_down_ ||
      restart_waiting_ || usb_reset_phase_ != USBResetPhase::IDLE || !usb::mounted() || usb::reconnecting() ||
      !usb::idle() || usb::pending_events() || usb::generation() != transport_generation_ ||
      session_.pending() || ack_active_ || manual_tx_pending_ || energy_phase_ ||
      (navigation_ != NavigationPhase::IDLE && navigation_ != NavigationPhase::FAILED)) {
    zone_message(0, "Not sent. Check connection or wait for the current operation."); ESP_LOGW(TAG, "Experimental K1 refused: transport unavailable or transaction active"); return;
  }
  // Experimental heating bounds; the operator verifies the actual Air mode.
  constexpr float minimum = 16.0f, maximum = 24.0f;
  const int target = int(current) + (increase ? 50 : -50);
  if (target < 0 || !setpoint_command(0, target / 100.0f, command, minimum, maximum) ||
      !session_.begin_experimental_k1(command, now, minimum, maximum)) {
    zone_message(0, "Not sent. Choose a valid temperature."); ESP_LOGW(TAG, "Experimental K1 refused: invalid value or outside applicable limits"); return;
  }
  ESP_LOGW(TAG, "Experimental K1 current=%u source=%02X age_ms=%lu requested=%u active_page=%02X; fixed heating limits=%.1f..%.1f; verify actual mode and setpoint independently", unsigned(current), unsigned(source), (unsigned long)(now-observed_at), unsigned(command.value), unsigned(session_.active_page), minimum, maximum);
  for (size_t offset=0; offset<command.frame.size; offset+=32) {
    char line[97]{}; const auto count=std::min(size_t(32),size_t(command.frame.size)-offset);
    for(size_t n=0;n<count;n++) std::snprintf(line+n*3,4,"%02X ",command.frame.bytes[offset+n]);
    ESP_LOGI(TAG,"Experimental K1 TX +%03u: %s",unsigned(offset),line);
  }
  uint16_t latest=0; uint8_t latest_source=0; uint32_t latest_at=0; const uint32_t submit_at=now_ms();
  if (!usb::mounted() || !usb::idle() || usb::pending_events() || usb::generation()!=transport_generation_ ||
      !session_.experimental_k1_value(latest,latest_source,latest_at) || latest!=current || latest_source!=source || latest_at!=observed_at) {
    ESP_LOGW(TAG,"Experimental K1 refused before submission: evidence or transport changed; no frame sent");
    session_.delivered(false,submit_at); command_message_(command, "Not sent. Check the connection and try again."); publish_diagnostics_(submit_at); return;
  }
  rewrite24_active_=true;
  if (!usb::submit(command.frame.bytes.data(),command.frame.size)) {
    ESP_LOGE(TAG,"Experimental K1 USB submission refused; no retry"); session_.delivered(false,now_ms()); command_message_(command, "Not sent. Check the connection and try again."); rewrite24_active_=false;
  } else { command_message_(command, "Request accepted. Waiting for delivery."); ESP_LOGI(TAG,"Experimental K1 submitted: awaiting USB delivery"); }
  publish_diagnostics_(now_ms());
}
void AldesUSB::request_setpoint(uint8_t zone, float temperature) {
  Command command; command.kind=CommandKind::SETPOINT; command.zone=zone;
  float minimum=16, maximum=30;
  const auto now=now_ms();
  if (session_.pending() || ack_active_ || manual_tx_pending_ || energy_phase_ || navigation_ != NavigationPhase::IDLE) {
    unavailable_message_(command); session_.reject(); return;
  }
  if (zone < zones_.size() && session_.available(now) && session_.report.setpoints[zone] == 0) {
    session_.reject(); command_message_(command, "Not sent. Turn this thermostat on first."); ESP_LOGW(TAG, "Zone is individually off; restore it before changing the target"); return;
  }
  if(limits_seen_ && now-limits_at_<=86400000U && session_.available(now)) {
    const auto mode=session_.report.air;
    if(mode>=1 && mode<=8){const unsigned i=mode>=5?2:0; minimum=setpoint_limits_[i];maximum=setpoint_limits_[i+1];}
  }
  if (zone >= 6 || !zones_[zone].enabled || !setpoint_command(zone, temperature, command, minimum, maximum)) {
    session_.reject(); command_message_(command, "Not sent. Choose a valid temperature."); ESP_LOGW(TAG, "Invalid setpoint request (K1-K6, 16-30 C, 0.5 C step only)"); return;
  }
  request_(command);
}
void AldesUSB::request_zone_mode(uint8_t zone, climate::ClimateMode mode) {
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
  float minimum=16, maximum=30;
  if (limits_seen_ && now-limits_at_<=86400000U) { const unsigned i=cool?2:0; minimum=setpoint_limits_[i];maximum=setpoint_limits_[i+1]; }
  Command command;
  if (!setpoint_command(zone, remembered/100.0f, command, minimum, maximum)) {
    session_.reject(); command_message_(feedback, "Not sent. Saved temperature is outside current limits."); ESP_LOGW(TAG, "Confirmed zone target cannot be restored within current limits"); return;
  }
  request_(command);
}
void AldesUSB::request_mode(bool ecs, uint8_t mode) {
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
      !session_.pending() && !ack_active_ && !manual_tx_pending_ && !energy_phase_ &&
      navigation_ == NavigationPhase::IDLE;
}
void AldesUSB::request_(const Command &command) {
  const uint32_t now = now_ms();
  // Check live transport as well as session state; API requests can arrive between loops.
  if (!writes_available_(now) || !session_.begin(command, now)) {
    unavailable_message_(command); session_.reject(); ESP_LOGW(TAG, "Settings request rejected: writes disabled, stale, not ready, or busy"); return;
  }
  if (raw_logging_) for(size_t offset=0;offset<command.frame.size;offset+=32) {
    char line[97]{};const auto count=std::min(size_t(32),size_t(command.frame.size)-offset);
    for(size_t i=0;i<count;i++)std::snprintf(line+i*3,4,"%02X ",command.frame.bytes[offset+i]);
    ESP_LOGI(TAG,"Settings TX +%03u: %s",unsigned(offset),line);
  }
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
      static const char *const names[] = {"Initialization", "Domestic Hot Water", "Air", "Standby", "Safety Standby", "Switching"};
      if (r->valve_routing < 6) publish_changed(valve_routing_, std::string(names[r->valve_routing]));
      else publish_changed(valve_routing_, std::string("Unknown (") + std::to_string(r->valve_routing) + ")");
    }
  }
  publish_timestamp_(pac_clock_, r != nullptr ? r->clock : 0);
  publish_timestamp_(vacation_departure_, r != nullptr ? r->departure : 0);
  publish_timestamp_(vacation_return_, r != nullptr ? r->return_date : 0);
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
      float(framer_.resynchronized_frames), float(framer_.invalid + framer_.truncated - framer_.resynchronized_frames)};
  // Keep existing diagnostic indices (and HA identities); append the two new counters.
  const bool publish_ages = !ages_published_ || now - last_age_publish_ >= 10000;
  for (size_t i = 0; i < diagnostic_sensors_.size(); i++) {
    if ((i == 0 || i == 16) && !publish_ages) continue;
    if (diagnostic_sensors_[i] != nullptr) publish_changed(diagnostic_sensors_[i], values[i]);
  }
  if (publish_ages) { ages_published_ = true; last_age_publish_ = now; }
  const bool data = usb::mounted() && last_valid_ && now-last_valid_at_<=protocol::FRESH_MS;
  const bool writable = writes_available_(now);
  const bool flags[] = {usb::mounted(), data, session_.pending(), session_.available(now), writable};
  for (size_t i = 0; i < diagnostic_binary_.size(); i++) if (diagnostic_binary_[i] != nullptr) publish_changed(diagnostic_binary_[i], flags[i]);
  const char *status = !persistence_ok_ ? "persistence_error_tx_disabled" :
      usb_reset_phase_ == USBResetPhase::FAILED ? "usb_reset_failed" :
      usb_reset_phase_ != USBResetPhase::IDLE ? "usb_resetting" :
      restart_waiting_ && usb_restarts_ >= 3 ? "usb_restart_budget_exhausted" : restart_waiting_ ? "usb_off_restart_pending" :
      usb::reconnecting() ? "usb_reconnecting" :
      !usb::mounted() ? "usb_not_mounted" :
      writable ? "ready" : session_.pending() ? command_status_name(session_.status) :
      (ack_active_ || manual_tx_pending_ || energy_phase_ || navigation_!=NavigationPhase::IDLE) ? "protocol_transaction" : session_.recovery_blocked ? "recovery_blocked" :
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
