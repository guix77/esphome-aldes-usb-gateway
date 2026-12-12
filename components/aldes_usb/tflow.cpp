// SPDX-License-Identifier: MIT
#include "esphome/core/defines.h"
#ifdef USE_ALDES_USB_TFLOW
#include "tflow.h"
#include "usb_diagnostics.h"
#include "esphome/core/log.h"
#ifdef USE_CONTROLLER_REGISTRY
#include "esphome/core/controller_registry.h"
#endif
#include "esp_timer.h"
#include <cmath>
#include <algorithm>
#include <cstdio>

namespace esphome::aldes_usb {
static const char *const TAG = "aldes_usb";
static uint32_t now_ms() { return uint32_t(esp_timer_get_time() / 1000); }
void TFlowSensor::invalidate() {
  if (!has_state()) return;
  state = NAN; set_has_state(false); callback_.call(NAN);
#if defined(USE_CONTROLLER_REGISTRY) && defined(USE_SENSOR)
  ControllerRegistry::notify_sensor_update(this);
#endif
}
void TFlowTextSensor::invalidate() {
  if (!has_state()) return;
  state.clear(); set_has_state(false); callback_.call(state);
#if defined(USE_CONTROLLER_REGISTRY) && defined(USE_TEXT_SENSOR)
  ControllerRegistry::notify_text_sensor_update(this);
#endif
}
void TFlowNumber::control(float value) {
  if (kind_ == 0) parent_->request_temperature(value);
  else parent_->request_days(kind_, value);
}
void TFlowNumber::invalidate() {
  if (!has_state()) return;
  state = NAN; set_has_state(false); state_callback_.call(NAN);
#if defined(USE_CONTROLLER_REGISTRY) && defined(USE_NUMBER)
  ControllerRegistry::notify_number_update(this);
#endif
}
void TFlowModeSelect::control(const std::string &value) {
  const auto index = index_of(value);
  parent_->request_mode(index.has_value() ? uint8_t(*index + 1) : 0);
}
void TFlowModeSelect::invalidate() {
  if (!has_state()) return;
  set_has_state(false); state_callback_.call(active_index_);
#if defined(USE_CONTROLLER_REGISTRY) && defined(USE_SELECT)
  ControllerRegistry::notify_select_update(this);
#endif
}
void TFlowUSB::command_result_(const char *result) {
  if (last_command_ != nullptr) last_command_->publish_state(result);
}
bool TFlowUSB::request_days(uint8_t kind, float days) {
  if ((kind != 1 && kind != 2) || !std::isfinite(days) || days < 1 || days > 254 || std::floor(days) != days) {
    command_result_("Not sent. Duration must be 1-254 whole days."); return false;
  }
  if (kind == 1) {
    comfort_duration_ = uint8_t(days);
    if (comfort_days_ != nullptr) comfort_days_->publish_state(days);
  } else {
    vacation_duration_ = uint8_t(days);
    if (vacation_days_ != nullptr) vacation_days_->publish_state(days);
  }
  // Local draft only; this never submits a command or claims device readback.
  return true;
}
bool TFlowUSB::request_temperature(float temperature) {
  tflow::Command command;
  if (!tflow::encode_temperature(model_, temperature, command)) {
    command_result_("Not sent. Invalid temperature for configured model."); return false;
  }
  return request_(command, Pending::TEMPERATURE, temperature);
}
bool TFlowUSB::request_mode(uint8_t mode) {
  tflow::Command command;
  const auto days = mode == uint8_t(tflow::Mode::COMFORT) ? comfort_duration_ : vacation_duration_;
  if (!tflow::encode_mode(tflow::Mode(mode), days, command)) {
    command_result_("Not sent. Select a valid mode."); return false;
  }
  return request_(command, Pending::MODE, mode);
}
bool TFlowUSB::request_(const tflow::Command &command, Pending kind, float value) {
  check_transport_(); check_command_();
  const auto age = now_ms() - last_report_at_;
  if (stopped_ || !valid_ || rx_fault_ || quarantine_ || age > tflow::FRESH_MS ||
      !usb::mounted() || !usb::idle() || usb::pending_events() || pending_ != Pending::NONE) {
    command_result_("Not sent. Wait for fresh telemetry and an idle healthy transport."); return false;
  }
  // Bound both the deferred request's lifetime and the wait for USB completion.
  const auto lifetime = std::min(uint32_t(30000), tflow::FRESH_MS - age + 1);
  if (!usb::submit(command.data(), command.size(), lifetime)) {
    command_result_("Not sent. USB unavailable."); return false;
  }
  pending_ = kind; requested_ = value; delivered_ = false; submitted_at_ = now_ms();
  if (kind == Pending::TEMPERATURE && setpoint_ != nullptr) setpoint_->publish_state(value);
  if (kind == Pending::MODE && mode_ != nullptr) mode_->publish_state(size_t(value - 1));
  command_result_("Accepted locally. Optimistic display; waiting for USB delivery.");
  return true;
}
void TFlowUSB::sync_controls_() {
  if (setpoint_ != nullptr && pending_ != Pending::TEMPERATURE) {
    if (!valid_ || std::isnan(observed_temperature_)) setpoint_->invalidate();
    else if (!setpoint_->has_state() || setpoint_->state != observed_temperature_) setpoint_->publish_state(observed_temperature_);
  }
  if (mode_ != nullptr && pending_ != Pending::MODE) {
    if (!valid_ || observed_mode_ < 1 || observed_mode_ > 4) mode_->invalidate();
    else mode_->observed(size_t(observed_mode_ - 1));
  }
}
void TFlowUSB::finish_command_(const char *result) {
  if (pending_ == Pending::NONE) return;
  pending_ = Pending::NONE; delivered_ = false;
  // An armed IN transfer must be removed from the controller, not just forgotten.
  // Restart only USB enumeration, requiring a new host mount; never resubmit.
  if (!usb::idle()) {
    const bool stopped = usb::stop();
    if (!stopped) {
      stopped_ = true; mark_failed(); result = "Delivery unknown. USB stop failed; gateway disabled.";
    } else if (!stopped_ && !usb::start(true)) {
      stopped_ = true; mark_failed(); result = "Cancelled. USB restart failed; gateway disabled.";
    }
    quarantine_ = true; framer_.reset(); invalidate_();
  }
  sync_controls_(); command_result_(result);
}
void TFlowUSB::check_command_() {
  if (pending_ == Pending::NONE) return;
  const auto now = now_ms();
  if (!valid_ || now - last_report_at_ > tflow::FRESH_MS)
    finish_command_("Cancelled. Fresh telemetry lost; resynchronized.");
  else if (!delivered_ && now - submitted_at_ >= 30000)
    finish_command_("Delivery unknown. USB timeout; resynchronized, no retry.");
  else if (delivered_ && now - delivered_at_ >= 30000)
    finish_command_("Unconfirmed. Telemetry timeout; resynchronized, no retry.");
}
void TFlowUSB::setup() {
  framer_.set_callback(decoded_, this);
  usb::set_detailed_tracing(true);
  // Do not absorb a loss occurring during installation into our baseline.
  health_ = usb::stats();
  if (!usb::start()) { mark_failed(); stopped_ = true; return; }
  generation_ = usb::generation();
  if (comfort_days_ != nullptr) comfort_days_->publish_state(comfort_duration_);
  if (vacation_days_ != nullptr) vacation_days_->publish_state(vacation_duration_);
  command_result_("No command. Hygro+ B200-FAN controls have community hardware feedback; durations and other variants remain unvalidated.");
  ESP_LOGI(TAG, "T.Flow: community feedback confirms stable USB and basic controls on one Hygro+ B200-FAN (v0.5.0); durations and other variants remain unvalidated");
  publish_diagnostics_();
}
void TFlowUSB::decoded_(void *context, const tflow::Report &report, uint32_t at) {
  auto *self = static_cast<TFlowUSB *>(context);
  // Stage only. Recheck transport health after draining, before publication.
  self->staged_sequence_ = self->continuity_;
  self->staged_report_ = report; self->staged_at_ = at; self->staged_ = true;
}
void TFlowUSB::invalidate_() {
  valid_ = false; staged_ = false;
  finish_command_("Cancelled. Transport or telemetry lost; no retry.");
  sync_controls_();
  for (auto *s : sensors_) if (s != nullptr) s->invalidate();
  for (auto *s : flags_) if (s != nullptr) s->invalidate_state();
  if (software_ != nullptr) software_->invalidate();
  if (available_ != nullptr && (!available_->has_state() || available_->state)) available_->publish_state(false);
}
void TFlowUSB::lose_rx_() {
  rx_fault_ = true; quarantine_ = true; continuity_seen_ = false;
  framer_.reset(); invalidate_();
}
void TFlowUSB::check_transport_() {
  const auto s = usb::stats();
  // Counters are essential: the final lost packet/error may have no successor
  // carrying a continuity gap. Check independently of pop(), on every loop.
  const bool loss = s.overflows != health_.overflows || s.rx_errors != health_.rx_errors ||
                    s.rearm_errors != health_.rearm_errors;
  const bool trace_loss = s.trace_drops != health_.trace_drops;
  const auto generation = usb::generation();
  const bool reset = generation != generation_ || s.bus_resets != health_.bus_resets;
  health_ = s; generation_ = generation;
  if (loss || reset) lose_rx_();
  if (!usb::mounted()) { framer_.reset(); invalidate_(); }
  if (loss || trace_loss)
    ESP_LOGW(TAG, "CAPTURE_LOSS t_ms=%lu rx_dropped=%lu trace_dropped=%lu errors=%lu",
             (unsigned long)now_ms(), (unsigned long)s.overflows, (unsigned long)s.trace_drops,
             (unsigned long)(s.rx_errors + s.rearm_errors));
}
void TFlowUSB::loop() {
  if (stopped_) return;
  check_transport_();
  usb::service_diagnostics(); log_usb_traces();
  usb::Event event;
  for (size_t count = 0; count < 32 && usb::pop(event); count++) {
    log_capture_event(event, ++capture_sequence_);
    check_transport_();
    if (continuity_seen_ && event.continuity != continuity_ + 1U) lose_rx_();
    continuity_ = event.continuity; continuity_seen_ = true;
    if (event.kind == usb::EventKind::RESET || event.kind == usb::EventKind::RX_ERROR) lose_rx_();
    if (event.generation != generation_) { framer_.reset(); continue; }
    if (pending_ != Pending::NONE && event.kind == usb::EventKind::TX_FAILED)
      finish_command_("Delivery failed. Resynchronized, no retry.");
    if (pending_ != Pending::NONE && !delivered_ && event.kind == usb::EventKind::TX_DONE) {
      if (event.at - submitted_at_ >= 30000) {
        finish_command_("Delivery unknown. USB timeout; resynchronized, no retry.");
      } else {
        delivered_ = true; delivered_at_ = event.at; delivered_sequence_ = event.continuity;
        framer_.reset();  // A pre-delivery partial report cannot confirm this command.
        command_result_("Sent. Waiting for telemetry confirmation.");
      }
    }
    if (!quarantine_ && usb::mounted() && event.kind == usb::EventKind::PACKET)
      framer_.feed(event.data, event.size, event.at);
  }
  check_transport_();
  if (quarantine_) {
    // Keep logging the entire backlog, never decode reports queued before a
    // counter-only loss. Cancellation may stop an owned TX; no application recovery.
    if (!usb::pending_events()) { quarantine_ = false; continuity_seen_ = false; }
    staged_ = false;
  }
  const uint32_t now = now_ms();
  framer_.expire(now);
  if (staged_ && usb::mounted() && now - staged_at_ <= tflow::FRESH_MS) publish_report_();
  staged_ = false;
  if (valid_ && now_ms() - last_report_at_ > tflow::FRESH_MS) invalidate_();
  // Also catch a callback-side loss during entity publication, without waiting
  // for another USB event or the freshness timeout.
  check_transport_();
  check_command_();
  publish_diagnostics_();
}
void TFlowUSB::publish_report_() {
  valid_ = true; report_seen_ = true; rx_fault_ = false; last_report_at_ = staged_at_;
  observed_temperature_ = float(staged_report_.value(tflow::Field::SETPOINT));
  observed_mode_ = staged_report_.bytes[6] & 7;
  if (pending_ != Pending::NONE && delivered_ &&
      int32_t(staged_sequence_ - delivered_sequence_) > 0 &&
      staged_at_ - delivered_at_ < 30000 && now_ms() - delivered_at_ < 30000 &&
      ((pending_ == Pending::TEMPERATURE && observed_temperature_ == requested_) ||
       (pending_ == Pending::MODE && observed_mode_ == requested_))) {
    const bool mode = pending_ == Pending::MODE;
    const bool duration = mode && requested_ >= 3;
    finish_command_(duration ? "Confirmed provisionally by mode telemetry. Duration not confirmed." :
                    mode ? "Confirmed provisionally by mode telemetry." : "Confirmed by telemetry.");
  }
  sync_controls_();
  for (size_t i = 0; i < sensors_.size(); i++) {
    auto *s = sensors_[i]; if (s == nullptr) continue;
    const float value = float(staged_report_.value(tflow::Field(i)));
    if (std::isnan(value)) s->invalidate();
    else if (!s->has_state() || s->state != value) s->publish_state(value);
  }
  for (size_t i = 0; i < flags_.size(); i++) {
    auto *s = flags_[i]; if (s == nullptr) continue;
    bool value;
    if (!staged_report_.flag(tflow::Flag(i), value)) s->invalidate_state();
    else if (!s->has_state() || s->state != value) s->publish_state(value);
  }
  if (software_ != nullptr) {
    char software[3]; std::snprintf(software, sizeof(software), "%02X", unsigned(staged_report_.bytes[4]));
    if (!software_->has_state() || software_->state != software) software_->publish_state(software);
  }
}
void TFlowUSB::publish_diagnostics_() {
  const auto s = usb::stats();
  const uint32_t values[] = {s.rx_packets, s.rx_errors + s.rearm_errors, s.overflows, s.trace_drops,
    s.bus_resets, framer_.valid, framer_.invalid, framer_.truncated};
  for (size_t i = 0; i < 8; i++)
    if (counters_[i] && (!counters_[i]->has_state() || counters_[i]->state != float(values[i])))
      counters_[i]->publish_state(float(values[i]));
  const auto now = now_ms();
  if (counters_[8] && (!counters_[8]->has_state() || now - last_publish_ >= 1000)) {
    counters_[8]->publish_state(report_seen_ ? (now - last_report_at_) / 1000.0f : NAN);
    last_publish_ = now;
  }
  const bool mounted = !stopped_ && usb::mounted();
  if (mounted_ && (!mounted_->has_state() || mounted_->state != mounted)) mounted_->publish_state(mounted);
  if (available_ && (!available_->has_state() || available_->state != valid_)) available_->publish_state(valid_);
  const std::string status = stopped_ ? "stopped" : !mounted ? "waiting_for_host" :
      rx_fault_ ? "rx_loss" : valid_ ? "receiving" : report_seen_ ? "stale" : "waiting_for_report";
  if (status_ && (!status_->has_state() || status_->state != status)) status_->publish_state(status);
  const std::string capture = stopped_ ? "stopped" :
      (s.overflows || s.trace_drops || s.rx_errors || s.rearm_errors) ? "capture_loss" :
      mounted ? "capturing" : "waiting_for_host";
  if (capture_status_ && (!capture_status_->has_state() || capture_status_->state != capture))
    capture_status_->publish_state(capture);
}
void TFlowUSB::dump_config() {
  ESP_LOGCONFIG(TAG, "Aldes T.Flow: 77-byte reader with explicit native commands; community-tested on one Hygro+ B200-FAN; durations and other variants remain unvalidated");
  ESP_LOGCONFIG(TAG, "  Explicit commands only; confirmation 30s after USB delivery; freshness 60s");
}
void TFlowUSB::on_shutdown() {
  stopped_ = true; framer_.reset(); invalidate_();
  if (!usb::stop()) mark_failed();
  publish_diagnostics_();
}
}  // namespace esphome::aldes_usb

#endif  // USE_ALDES_USB_TFLOW
