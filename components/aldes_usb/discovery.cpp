// SPDX-License-Identifier: Apache-2.0
#include "discovery.h"
#include "usb_transport.h"
#include "usb_diagnostics.h"
#include "esphome/core/log.h"
#include "esp_timer.h"

namespace esphome::aldes_usb {
static const char *const TAG = "aldes_usb";
static uint32_t now_ms() { return uint32_t(esp_timer_get_time() / 1000); }
void DiscoveryUSB::setup() {
#if defined(USE_ALDES_USB_APPLICATION_TX) && !defined(USE_ALDES_USB_DISCOVERY)
  ESP_LOGE(TAG, "Discovery refused: firmware permits application TX");
  mark_failed(); return;
#endif
  usb::set_detailed_tracing(true);
  if (!usb::start()) { ESP_LOGE(TAG, "Discovery USB installation failed"); mark_failed(); return; }
  ESP_LOGI(TAG, "Discovery started: application TX prohibited; raw USB payload capture, no T.One processing");
  publish_();
}
void DiscoveryUSB::loop() {
  if (stopped_) return;
  usb::service_diagnostics();
  log_usb_traces();
  // Preserve every queued packet, including old generations, malformed application
  // bytes, short packets and ZLPs. No protocol-dependent filtering or queue flush.
  usb::Event event;
  // Bound main-loop work even if an unknown host continuously fills the queue.
  for (size_t count = 0; count < 32 && usb::pop(event); count++)
    log_capture_event(event, ++sequence_);
  const auto stats = usb::stats();
  if (dropped_ != stats.overflows || trace_dropped_ != stats.trace_drops ||
      errors_ != stats.rx_errors + stats.rearm_errors) {
    dropped_ = stats.overflows; trace_dropped_ = stats.trace_drops;
    errors_ = stats.rx_errors + stats.rearm_errors;
    ESP_LOGW(TAG, "CAPTURE_LOSS t_ms=%lu rx_dropped=%lu trace_dropped=%lu errors=%lu",
             (unsigned long)now_ms(), (unsigned long)dropped_,
             (unsigned long)trace_dropped_, (unsigned long)errors_);
    publish_();
  }
  if (now_ms() - last_publish_ >= 1000) { publish_(); last_publish_ = now_ms(); }
}
void DiscoveryUSB::publish_() {
  const auto s = usb::stats();
  const uint32_t values[] = {s.rx_packets, s.rx_errors+s.rearm_errors, s.overflows, s.trace_drops,
    s.bus_resets, s.device_descriptors, s.configuration_descriptors, s.string_descriptors,
    s.get_lc, s.set_lc, s.set_cls, s.send_break};
  for (size_t i = 0; i < counters_.size(); i++)
    if (counters_[i] && (!counters_[i]->has_state() || counters_[i]->state != float(values[i])))
      counters_[i]->publish_state(float(values[i]));
  const bool mounted = !stopped_ && usb::mounted();
  if (mounted_ && (!mounted_->has_state() || mounted_->state != mounted)) mounted_->publish_state(mounted);
  const std::string status = stopped_ ? "stopped" :
      (s.overflows || s.trace_drops || s.rx_errors || s.rearm_errors) ? "capture_loss" :
      mounted ? "capturing" : "waiting_for_host";
  if (status_ && (!status_->has_state() || status_->state != status)) status_->publish_state(status);
}
void DiscoveryUSB::dump_config() {
  ESP_LOGCONFIG(TAG, "Aldes USB Discovery: Connect Box device personality, native GPIO19/20");
  ESP_LOGCONFIG(TAG, "  Application TX: prohibited; USB/IRQ/EP0 tracing: enabled");
}
void DiscoveryUSB::on_shutdown() {
  stopped_ = true;
  if (!usb::stop()) { ESP_LOGE(TAG, "Discovery USB shutdown failed"); mark_failed(); }
  publish_();
}
}
