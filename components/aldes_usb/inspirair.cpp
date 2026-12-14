// SPDX-License-Identifier: MIT
#include "esphome/core/defines.h"
#ifdef USE_ALDES_USB_INSPIRAIR
#include "inspirair.h"
#include "stream_capture.h"
#include "esphome/core/log.h"
#include "esp_timer.h"
#include <cmath>
#include <algorithm>
#include <cstdio>
namespace esphome::aldes_usb {
static const char *const TAG = "aldes_usb";
static uint32_t now_ms() { return uint32_t(esp_timer_get_time() / 1000); }
void InspirAIRUSB::halt_() {
  halted_ = true; pending_ = drained_ = staged_ = false; parser_.reset();
  // Stop polling. Late responses are ignored; native bytes cannot be cancelled.
  seen_.fill(false);
}
bool InspirAIRUSB::healthy_() {
  if (halted_) return false;
  if (started_poll_ && !link_available_) { halt_(); return false; }
  return true;
}
void InspirAIRUSB::setup() {
  parser_.configure(slave_, decoded_, this);
  next_at_ = now_ms() + inspirair::POLL_MS;
  diagnostics_();
}
void InspirAIRUSB::decoded_(void *context, const inspirair::Response &response, uint32_t at) {
  auto *self = static_cast<InspirAIRUSB *>(context);
  if (!self->pending_ || !self->drained_ || self->staged_ ||
      at - self->drained_at_ >= inspirair::RESPONSE_MS) return;
  if (!response.exception && response.words != inspirair::REGISTERS[self->slot_].words) return;
  self->staged_response_ = response; self->staged_at_ = at; self->staged_ = true;
}
void InspirAIRUSB::loop() {
  if (!healthy_()) { diagnostics_(); return; }
  auto now = now_ms();
  if (pending_ && now - (drained_ ? drained_at_ : submitted_) >=
      (drained_ ? inspirair::RESPONSE_MS : inspirair::DELIVERY_MS)) halt_();
  if (pending_ && !drained_ && !halted_) {
    const auto result = flush();
    if (now_ms() - submitted_ >= inspirair::DELIVERY_MS) halt_();
    else if (result == uart::UARTFlushResult::UART_FLUSH_RESULT_SUCCESS) {
      drained_ = true; drained_at_ = now_ms(); parser_.reset();
    } else if (result != uart::UARTFlushResult::UART_FLUSH_RESULT_TIMEOUT) halt_();
  }
  for (size_t read = 0; !halted_ && read < 4096 && available(); ) {
    uint8_t bytes[64]; const size_t n = std::min(sizeof(bytes), available());
    if (!read_array(bytes, n)) { halt_(); break; }
    read += n; rx_bytes_ += n; log_stream(bytes, n, now_ms(), sequence_);
    if (pending_ && drained_) parser_.feed(bytes, n, now_ms());
  }
  if (!healthy_()) { diagnostics_(); return; }
  now = now_ms();  // flush/read/logging can advance time beyond the loop snapshot.
  // Drain the entire backlog before publishing or changing registers.
  if (!available() && staged_) {
    const auto response = staged_response_;
    pending_ = drained_ = staged_ = false; parser_.reset();
    if (response.exception) {
      rejected_[slot_] = true; seen_[slot_] = false;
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
    if (seen_[i] && now - received_[i] > inspirair::FRESH_MS) seen_[i] = false;
  if (!pending_ && link_available_ && !available() && int32_t(now - next_at_) >= 0) {
    size_t skipped = 0;
    while (skipped < rejected_.size() && rejected_[slot_]) { slot_ = (slot_+1) % rejected_.size(); skipped++; }
    if (skipped < rejected_.size()) {
      const auto request = inspirair::request(slave_, slot_);
      if (inspirair::allowed_request(request.data(), request.size(), slave_)) {
        started_poll_ = pending_ = true; submitted_ = now_ms(); parser_.reset();
        write_array(request.data(), request.size());
        log_stream(request.data(), request.size(), now_ms(), sequence_, true);
      }
    }
  }
  healthy_(); diagnostics_();
}
void InspirAIRUSB::diagnostics_() {
  const auto now = now_ms();
  const uint32_t values[] = {rx_bytes_, parser_.valid, parser_.invalid, parser_.truncated};
  for (size_t i = 0; i < 4; i++)
    if (counters_[i] && (!counters_[i]->has_state() || counters_[i]->state != float(values[i]))) counters_[i]->publish_state(values[i]);
  if (counters_[4] && (!counters_[4]->has_state() || now - last_diag_ >= 1000)) {
    counters_[4]->publish_state(report_seen_ ? (now-last_report_)/1000.0f : NAN); last_diag_ = now;
  }
  bool available = false; for (bool seen : seen_) available |= seen;
  const bool mounted = !halted_ && link_available_;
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
