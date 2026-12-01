// SPDX-License-Identifier: MIT
#include "tflow.h"
#include "usb_diagnostics.h"
#include "esphome/core/log.h"
#ifdef USE_CONTROLLER_REGISTRY
#include "esphome/core/controller_registry.h"
#endif
#include "esp_timer.h"
#include <cmath>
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
void TFlowUSB::setup() {
#if defined(USE_ALDES_USB_APPLICATION_TX) && !defined(USE_ALDES_USB_TFLOW)
  ESP_LOGE(TAG, "T.Flow refused: firmware permits application TX");
  mark_failed(); stopped_ = true; return;
#endif
  framer_.set_callback(decoded_, this);
  usb::set_detailed_tracing(true);
  // Do not absorb a loss occurring during installation into our baseline.
  health_ = usb::stats();
  if (!usb::start()) { mark_failed(); stopped_ = true; return; }
  generation_ = usb::generation();
  ESP_LOGI(TAG, "T.Flow experimental: application TX prohibited; hardware compatibility unqualified");
  publish_diagnostics_();
}
void TFlowUSB::decoded_(void *context, const tflow::Report &report, uint32_t at) {
  auto *self = static_cast<TFlowUSB *>(context);
  // Stage only. Recheck transport health after draining, before publication.
  self->staged_report_ = report; self->staged_at_ = at; self->staged_ = true;
}
void TFlowUSB::invalidate_() {
  valid_ = false; staged_ = false;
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
    if (!quarantine_ && usb::mounted() && event.kind == usb::EventKind::PACKET)
      framer_.feed(event.data, event.size, event.at);
  }
  check_transport_();
  if (quarantine_) {
    // Keep logging the entire backlog, never decode reports queued before a
    // counter-only loss. No queue flush, USB recovery or application request.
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
  publish_diagnostics_();
}
void TFlowUSB::publish_report_() {
  valid_ = true; report_seen_ = true; rx_fault_ = false; last_report_at_ = staged_at_;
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
    s.bus_resets, s.device_descriptors, s.configuration_descriptors, s.string_descriptors,
    s.get_lc, s.set_lc, s.set_cls, s.send_break, framer_.valid, framer_.invalid, framer_.truncated};
  for (size_t i = 0; i < 15; i++)
    if (counters_[i] && (!counters_[i]->has_state() || counters_[i]->state != float(values[i])))
      counters_[i]->publish_state(float(values[i]));
  const auto now = now_ms();
  if (counters_[15] && (!counters_[15]->has_state() || now - last_publish_ >= 1000)) {
    counters_[15]->publish_state(report_seen_ ? (now - last_report_at_) / 1000.0f : NAN);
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
  ESP_LOGCONFIG(TAG, "Aldes T.Flow experimental: strict passive 77-byte reader; no hardware qualification");
  ESP_LOGCONFIG(TAG, "  Application TX prohibited; freshness 60s; raw USB capture enabled");
}
void TFlowUSB::on_shutdown() {
  stopped_ = true; framer_.reset(); invalidate_();
  if (!usb::stop()) mark_failed();
  publish_diagnostics_();
}
}  // namespace esphome::aldes_usb
