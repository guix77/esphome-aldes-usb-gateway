// SPDX-License-Identifier: MIT
#include "esphome/core/defines.h"
#ifdef USE_ALDES_USB_TFLOW
#include "tflow.h"
#include "stream_capture.h"
#include "esphome/core/log.h"
#include "esp_timer.h"
#include <cmath>
#include <algorithm>
#include <cstdio>

namespace esphome::aldes_usb {
static const char *const TAG = "aldes_usb";
static uint32_t now_ms() { return uint32_t(esp_timer_get_time() / 1000); }
void TFlowNumber::control(float value) {
  if (kind_ == 0) parent_->request_temperature(value);
  else parent_->request_days(kind_, value);
}
void TFlowModeSelect::control(const std::string &value) {
  const auto index = index_of(value);
  parent_->request_mode(index.has_value() ? uint8_t(*index + 1) : 0);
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
  if (stopped_ || !valid_ || rx_fault_ || age > tflow::FRESH_MS ||
      !link_available_ || tx_pending_ || available() || framer_.partial() || pending_ != Pending::NONE) {
    command_result_("Not sent. Wait for fresh telemetry and an idle healthy transport."); return false;
  }
  tx_pending_ = true;
  write_array(command.data(), command.size());
  log_stream(command.data(), command.size(), now_ms(), capture_sequence_, true);
  pending_ = kind; requested_ = value; drained_ = false; submitted_at_ = now_ms(); submitted_sequence_ = report_sequence_;
  if (kind == Pending::TEMPERATURE && setpoint_ != nullptr) setpoint_->publish_state(value);
  if (kind == Pending::MODE && mode_ != nullptr) mode_->publish_state(size_t(value - 1));
  command_result_("Requested. Optimistic display; waiting for telemetry confirmation.");
  return true;
}
void TFlowUSB::sync_controls_() {
  if (setpoint_ != nullptr && pending_ != Pending::TEMPERATURE && std::isfinite(observed_temperature_)) {
    if (!setpoint_->has_state() || setpoint_->state != observed_temperature_) setpoint_->publish_state(observed_temperature_);
  }
  if (mode_ != nullptr && pending_ != Pending::MODE && observed_mode_ >= 1 && observed_mode_ <= 4) {
    mode_->observed(size_t(observed_mode_ - 1));
  }
}
void TFlowUSB::finish_command_(const char *result) {
  if (pending_ == Pending::NONE) return;
  pending_ = Pending::NONE; drained_ = false;
  // UART cannot withdraw submitted bytes. Do not allow another transaction
  // after uncertain local drain; an explicit gateway restart is required.
  if (tx_pending_) { stopped_ = true; valid_ = false; result = "Delivery unknown. Restart gateway; no retry."; }
  sync_controls_(); command_result_(result);
}
void TFlowUSB::check_command_() {
  if (pending_ == Pending::NONE) return;
  const auto now = now_ms();
  if (!valid_ || now - last_report_at_ > tflow::FRESH_MS)
    finish_command_("Cancelled. Fresh telemetry lost; resynchronized.");
  else if (!drained_ && now - submitted_at_ >= 30000)
    finish_command_("Delivery unknown. TX drain timeout; restart required, no retry.");
  else if (drained_ && now - drained_at_ >= 30000)
    finish_command_("Unconfirmed. Telemetry timeout; resynchronized, no retry.");
}
void TFlowUSB::setup() {
  framer_.set_callback(decoded_, this);
  if (comfort_days_ != nullptr) comfort_days_->publish_state(comfort_duration_);
  if (vacation_days_ != nullptr) vacation_days_->publish_state(vacation_duration_);
  command_result_("No command. Hygro+ B200-FAN controls have community hardware feedback; durations and other variants remain unvalidated.");
  ESP_LOGI(TAG, "T.Flow: community feedback confirms stable USB and basic controls on one Hygro+ B200-FAN (v0.5.0); durations and other variants remain unvalidated");
  publish_diagnostics_();
}
void TFlowUSB::decoded_(void *context, const tflow::Report &report, uint32_t at) {
  auto *self = static_cast<TFlowUSB *>(context);
  // Stage only. Recheck transport health after draining, before publication.
  self->staged_sequence_ = ++self->report_sequence_;
  self->staged_report_ = report; self->staged_at_ = at; self->staged_ = true;
}
void TFlowUSB::invalidate_() {
  valid_ = false; staged_ = false;
  finish_command_("Cancelled. Transport or telemetry lost; no retry.");
  sync_controls_();
  if (available_ != nullptr && (!available_->has_state() || available_->state)) available_->publish_state(false);
}
void TFlowUSB::check_transport_() {
  if (link_available_ != link_was_available_) {
    link_was_available_ = link_available_; framer_.reset(); invalidate_();
  }
  if (!link_available_) { framer_.reset(); invalidate_(); }
}
void TFlowUSB::loop() {
  if (stopped_) { publish_diagnostics_(); return; }
  check_transport_(); check_command_();
  if (stopped_) { publish_diagnostics_(); return; }
  if (tx_pending_) {
    const auto result = flush();
    if (now_ms() - submitted_at_ >= 30000) {
      finish_command_("Delivery unknown. Restart gateway; no retry.");
    } else if (result == uart::UARTFlushResult::UART_FLUSH_RESULT_SUCCESS) {
      tx_pending_ = false; drained_ = true; drained_at_ = now_ms();
      framer_.reset();
    } else if (result != uart::UARTFlushResult::UART_FLUSH_RESULT_TIMEOUT) {
      finish_command_("Delivery unknown. Restart gateway; no retry.");
    }
  }
  for (size_t read = 0; !stopped_ && read < 4096 && available(); ) {
    uint8_t bytes[64]; const size_t n = std::min(sizeof(bytes), available());
    if (!read_array(bytes, n)) { rx_fault_ = true; framer_.reset(); invalidate_(); break; }
    read += n; rx_bytes_ += n; log_stream(bytes, n, now_ms(), capture_sequence_);
    if (link_available_) framer_.feed(bytes, n, now_ms());
  }
  const uint32_t now = now_ms(); framer_.expire(now);
  if (staged_ && !available() && link_available_ && !stopped_) { publish_report_(); staged_ = false; }
  if (valid_ && now_ms() - last_report_at_ > tflow::FRESH_MS) invalidate_();
  check_transport_(); check_command_(); publish_diagnostics_();
}
void TFlowUSB::publish_report_() {
  valid_ = true; report_seen_ = true; rx_fault_ = false; last_report_at_ = staged_at_;
  const float temperature = float(staged_report_.value(tflow::Field::SETPOINT));
  const uint8_t mode = staged_report_.bytes[6] & 7;
  if (std::isfinite(temperature)) observed_temperature_ = temperature;
  if (mode >= 1 && mode <= 4) observed_mode_ = mode;
  if (pending_ != Pending::NONE && drained_ &&
      int32_t(staged_sequence_ - submitted_sequence_) > 0 &&
      staged_at_ - drained_at_ < 30000 && now_ms() - drained_at_ < 30000 &&
      ((pending_ == Pending::TEMPERATURE && temperature == requested_) ||
       (pending_ == Pending::MODE && mode == requested_))) {
    const bool mode = pending_ == Pending::MODE;
    const bool duration = mode && requested_ >= 3;
    finish_command_(duration ? "Confirmed provisionally by mode telemetry. Duration not confirmed." :
                    mode ? "Confirmed provisionally by mode telemetry." : "Confirmed by telemetry.");
  }
  sync_controls_();
  for (size_t i = 0; i < sensors_.size(); i++) {
    auto *s = sensors_[i]; if (s == nullptr) continue;
    const float value = float(staged_report_.value(tflow::Field(i)));
    if (std::isfinite(value) && (!s->has_state() || s->state != value)) s->publish_state(value);
  }
  for (size_t i = 0; i < flags_.size(); i++) {
    auto *s = flags_[i]; if (s == nullptr) continue;
    bool value;
    if (staged_report_.flag(tflow::Flag(i), value) && (!s->has_state() || s->state != value)) s->publish_state(value);
  }
  if (software_ != nullptr) {
    char software[3]; std::snprintf(software, sizeof(software), "%02X", unsigned(staged_report_.bytes[4]));
    if (!software_->has_state() || software_->state != software) software_->publish_state(software);
  }
}
void TFlowUSB::publish_diagnostics_() {
  const uint32_t values[] = {rx_bytes_, framer_.valid, framer_.invalid, framer_.truncated};
  for (size_t i = 0; i < 4; i++)
    if (counters_[i] && (!counters_[i]->has_state() || counters_[i]->state != float(values[i])))
      counters_[i]->publish_state(float(values[i]));
  const auto now = now_ms();
  if (counters_[4] && (!counters_[4]->has_state() || now - last_publish_ >= 1000)) {
    counters_[4]->publish_state(report_seen_ ? (now - last_report_at_) / 1000.0f : NAN);
    last_publish_ = now;
  }
  const bool mounted = link_available_;
  if (mounted_ && (!mounted_->has_state() || mounted_->state != mounted)) mounted_->publish_state(mounted);
  if (available_ && (!available_->has_state() || available_->state != valid_)) available_->publish_state(valid_);
  const std::string status = stopped_ ? "stopped" : !mounted ? "waiting_for_host" :
      rx_fault_ ? "rx_loss" : valid_ ? "receiving" : report_seen_ ? "stale" : "waiting_for_report";
  if (status_ && (!status_->has_state() || status_->state != status)) status_->publish_state(status);
  const std::string capture = stopped_ ? "stopped" : link_available_ ? "capturing_stream" : "waiting_for_link";
  if (capture_status_ && (!capture_status_->has_state() || capture_status_->state != capture))
    capture_status_->publish_state(capture);
}
void TFlowUSB::dump_config() {
  ESP_LOGCONFIG(TAG, "Aldes T.Flow: 77-byte reader with explicit native commands; community-tested on one Hygro+ B200-FAN; durations and other variants remain unvalidated");
  ESP_LOGCONFIG(TAG, "  Explicit commands only; confirmation 30s after local TX drain; delivery unobservable; freshness 60s");
}
void TFlowUSB::on_shutdown() {
  stopped_ = true; framer_.reset(); invalidate_();
  publish_diagnostics_();
}
}  // namespace esphome::aldes_usb

#endif  // USE_ALDES_USB_TFLOW
