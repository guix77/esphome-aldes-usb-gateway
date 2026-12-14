// SPDX-License-Identifier: MIT
#include "discovery.h"
#include "stream_capture.h"
#include "esphome/core/hal.h"
#include <algorithm>
namespace esphome::aldes_usb {
void DiscoveryUSB::setup() { publish_(); }
void DiscoveryUSB::loop() {
  if (stopped_) return;
  for (size_t read = 0; read < 4096 && available(); ) {
    uint8_t bytes[64]; const size_t n = std::min(sizeof(bytes), available());
    if (!read_array(bytes, n)) break;
    read += n; rx_bytes_ += n; log_stream(bytes, n, millis(), sequence_);
  }
  if (millis() - last_publish_ >= 1000) { publish_(); last_publish_ = millis(); }
}
void DiscoveryUSB::publish_() {
  if (counters_[0] && (!counters_[0]->has_state() || counters_[0]->state != float(rx_bytes_)))
    counters_[0]->publish_state(float(rx_bytes_));
  const bool active = !stopped_ && link_available_;
  if (mounted_ && (!mounted_->has_state() || mounted_->state != active)) mounted_->publish_state(active);
  const std::string status = stopped_ ? "stopped" : active ? "capturing_stream" : "waiting_for_link";
  if (status_ && (!status_->has_state() || status_->state != status)) status_->publish_state(status);
}
void DiscoveryUSB::dump_config() { ESP_LOGCONFIG("aldes_usb", "Discovery: byte stream capture, no application TX"); }
void DiscoveryUSB::on_shutdown() { stopped_ = true; publish_(); }
}
