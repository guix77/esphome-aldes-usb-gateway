// SPDX-License-Identifier: MIT
#include "esphome/core/defines.h"
#ifdef USE_ALDES_USB_INSPIRAIR
#include "inspirair.h"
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
void InspirAIRSensor::invalidate() {
  if (!has_state()) return;
  state = NAN; set_has_state(false); callback_.call(NAN);
#if defined(USE_CONTROLLER_REGISTRY) && defined(USE_SENSOR)
  ControllerRegistry::notify_sensor_update(this);
#endif
}
void InspirAIRTextSensor::invalidate() {
  if (!has_state()) return;
  state.clear(); set_has_state(false); callback_.call(state);
#if defined(USE_CONTROLLER_REGISTRY) && defined(USE_TEXT_SENSOR)
  ControllerRegistry::notify_text_sensor_update(this);
#endif
}

void InspirAIRUSB::invalidate_(size_t slot) {
  seen_[slot] = false;
  if (sensors_[slot]) sensors_[slot]->invalidate();
  if (slot == 1 || slot == 2) { if (identities_[slot-1]) identities_[slot-1]->invalidate(); }
}
void InspirAIRUSB::halt_() {
  halted_ = true; pending_ = delivered_ = staged_ = false; parser_.reset();
  // Cancel an armed transfer in hardware. No restart or automatic retry.
  if (!usb::stop()) mark_failed();
  for (size_t i = 0; i < seen_.size(); i++) invalidate_(i);
}
bool InspirAIRUSB::healthy_() {
  if (halted_) return false;
  const auto s = usb::stats();
  const bool loss = s.overflows != health_.overflows || s.rx_errors != health_.rx_errors ||
      s.rearm_errors != health_.rearm_errors;
  const bool reset = s.bus_resets != health_.bus_resets || usb::generation() != generation_;
  if (reset && !started_poll_) {
    health_ = s; generation_ = usb::generation(); parser_.reset(); continuity_seen_ = false;
  }
  if (loss || (reset && started_poll_) || (started_poll_ && !usb::mounted())) { halt_(); return false; }
  return true;
}
void InspirAIRUSB::setup() {
  parser_.configure(slave_, decoded_, this);
  usb::set_inspirair_slave(slave_); usb::set_detailed_tracing(true);
  health_ = usb::stats();
  if (!usb::start()) { halted_ = true; mark_failed(); return; }
  generation_ = usb::generation(); next_at_ = now_ms() + inspirair::POLL_MS;
  diagnostics_();
}
void InspirAIRUSB::decoded_(void *context, const inspirair::Response &response, uint32_t at) {
  auto *self = static_cast<InspirAIRUSB *>(context);
  if (!self->pending_ || !self->delivered_ || self->staged_ ||
      at - self->delivered_at_ >= inspirair::RESPONSE_MS) return;
  if (!response.exception && response.words != inspirair::REGISTERS[self->slot_].words) return;
  self->staged_response_ = response; self->staged_at_ = at; self->staged_ = true;
}
void InspirAIRUSB::loop() {
  if (!healthy_()) { diagnostics_(); return; }
  usb::service_diagnostics(); log_usb_traces();
  auto now = now_ms();
  // Check deadlines BEFORE draining: a queued late completion cannot revive a request.
  if (pending_ && now - (delivered_ ? delivered_at_ : submitted_) >=
      (delivered_ ? inspirair::RESPONSE_MS : inspirair::DELIVERY_MS)) halt_();
  usb::Event event;
  for (size_t count = 0; !halted_ && count < 32 && usb::pop(event); count++) {
    log_capture_event(event, ++sequence_);
    if (!healthy_()) break;
    if (!started_poll_ && event.generation != generation_) continue;
    if ((continuity_seen_ && event.continuity != continuity_ + 1U) || event.generation != generation_ ||
        event.kind == usb::EventKind::RX_ERROR || (event.kind == usb::EventKind::RESET && started_poll_)) {
      halt_(); break;
    }
    continuity_seen_ = true; continuity_ = event.continuity;
    if (pending_ && event.kind == usb::EventKind::TX_FAILED) { halt_(); break; }
    if (pending_ && !delivered_ && event.kind == usb::EventKind::TX_DONE) {
      if (event.at - submitted_ >= inspirair::DELIVERY_MS) { halt_(); break; }
      delivered_ = true; delivered_at_ = event.at; parser_.reset();
    }
    if (pending_ && delivered_ && event.kind == usb::EventKind::PACKET)
      parser_.feed(event.data, event.size, event.at);
  }
  if (!healthy_()) { diagnostics_(); return; }
  // Drain the entire backlog and recheck health before publishing or changing registers.
  if (!usb::pending_events() && staged_) {
    const auto response = staged_response_;
    pending_ = delivered_ = staged_ = false; parser_.reset();
    if (response.exception) {
      rejected_[slot_] = true; invalidate_(slot_);
      ESP_LOGW(TAG, "InspirAIR register %04X rejected: exception %u; skipping until restart",
               inspirair::REGISTERS[slot_].address, response.exception);
    } else {
      seen_[slot_] = true; received_[slot_] = staged_at_; last_report_ = staged_at_; report_seen_ = true;
      if (slot_ == 1 || slot_ == 2) {
        char raw[10]; std::snprintf(raw, sizeof(raw), "%04X %04X", unsigned(response.data[0]), unsigned(response.data[1]));
        if (identities_[slot_-1]) identities_[slot_-1]->publish_state(raw);
      } else if (sensors_[slot_]) {
        const float value = (slot_ == 4 || slot_ == 5) ?
          float(response.data[0] < 0x8000 ? int32_t(response.data[0]) : int32_t(response.data[0]) - 65536) * 0.01f : response.data[0];
        sensors_[slot_]->publish_state(value);
      }
    }
    slot_ = (slot_ + 1) % inspirair::REGISTERS.size(); next_at_ = now + inspirair::POLL_MS;
  }
  for (size_t i = 0; i < seen_.size(); i++)
    if (seen_[i] && now - received_[i] > inspirair::FRESH_MS) invalidate_(i);
  if (!pending_ && usb::mounted() && usb::idle() && !usb::pending_events() && int32_t(now - next_at_) >= 0) {
    size_t skipped = 0;
    while (skipped < rejected_.size() && rejected_[slot_]) { slot_ = (slot_+1) % rejected_.size(); skipped++; }
    if (skipped < rejected_.size()) {
      const auto request = inspirair::request(slave_, slot_);
      if (usb::submit(request.data(), request.size(), inspirair::DELIVERY_MS)) {
        started_poll_ = pending_ = true; submitted_ = now; parser_.reset();
      } else next_at_ = now + inspirair::POLL_MS;
    }
  }
  healthy_(); diagnostics_();
}
void InspirAIRUSB::diagnostics_() {
  const auto s = usb::stats(); const auto now = now_ms();
  const uint32_t values[] = {s.rx_packets, s.rx_errors+s.rearm_errors, s.overflows, s.trace_drops,
      s.bus_resets, parser_.valid, parser_.invalid, parser_.truncated};
  for (size_t i = 0; i < 8; i++)
    if (counters_[i] && (!counters_[i]->has_state() || counters_[i]->state != float(values[i]))) counters_[i]->publish_state(values[i]);
  if (counters_[8] && (!counters_[8]->has_state() || now - last_diag_ >= 1000)) {
    counters_[8]->publish_state(report_seen_ ? (now-last_report_)/1000.0f : NAN); last_diag_ = now;
  }
  bool available = false; for (bool seen : seen_) available |= seen;
  const bool mounted = !halted_ && usb::mounted();
  if (mounted_ && (!mounted_->has_state() || mounted_->state != mounted)) mounted_->publish_state(mounted);
  if (available_ && (!available_->has_state() || available_->state != available)) available_->publish_state(available);
  const std::string status = halted_ ? "halted_restart_required" : !mounted ? "waiting_for_host" :
      available ? "receiving" : report_seen_ ? "stale" : "waiting_for_response";
  if (status_ && (!status_->has_state() || status_->state != status)) status_->publish_state(status);
}
void InspirAIRUSB::dump_config() {
  ESP_LOGCONFIG(TAG, "InspirAIR Top experimental read-only FC03; slave %u; USB role/compatibility unverified", slave_);
}
void InspirAIRUSB::on_shutdown() { halt_(); diagnostics_(); }
}  // namespace esphome::aldes_usb
#endif
