#pragma once

#include <algorithm>
#include <cstdio>
#include <cstring>
#include "esp_timer.h"
#include "esphome/core/log.h"
#include "protocol.h"

namespace aldes_native_cdc_experiment {
namespace protocol = esphome::aldes_usb::protocol;

class Acquisition {
 public:
  Acquisition() { session_.set_options(false, true); }
  void stop() { stopped_ = true; }

  template<class Port, class IsMounted> bool request_k1(Port &port, IsMounted mounted, bool restore) {
    uint32_t now = now_();
    if (stopped_ || tx_halted_ || tx_buffers_pending_ || setting_pending_ || rx_fault_ || buffer_.size ||
        port.available() || !mounted() || !session_.ready(now) || session_.report.air > 8) {
      ESP_LOGW(TAG, "K1 button refused: need fresh ready report 0x21, idle stream and no pending request");
      return false;
    }
    if (restore != original_k1_saved_) {
      ESP_LOGW(TAG, "K1 button refused: %s", restore ? "no original K1 saved" : "restore the existing experiment first");
      return false;
    }
    const uint16_t current = session_.report.setpoints[0];
    const uint16_t target = restore ? original_k1_ : uint16_t(current + 100);
    protocol::Command command;
    // Reuse the existing whole-degree constructor, template, masks and checksum.
    if (current < 1600 || current > 3000 ||
        !protocol::setpoint_command(0, target / 100.0f, command)) {
      ESP_LOGW(TAG, "K1 button refused: require whole-degree targets within 16..30 C; Off/sentinels are excluded");
      return false;
    }
    ESP_LOGI(TAG, "K1 %s prepared: %.2f -> %.2f C", restore ? "restore" : "+1 C", current / 100.0f, target / 100.0f);
    now = now_();
    if (port.available() || !mounted() || !session_.ready(now)) {
      ESP_LOGW(TAG, "K1 request cancelled before submission: fresh idle evidence lost");
      return false;
    }
    if (!restore) { original_k1_ = current; original_k1_saved_ = true; }
    setting_command_ = command;
    setting_requested_sequence_ = session_.report_sequence;
    setting_requested_at_ = tx_requested_at_ = now;
    setting_pending_ = tx_buffers_pending_ = true;
    restoring_k1_ = restore;
    port.write_array(command.frame.bytes.data(), command.frame.size);
    ESP_LOGI(TAG, "K1 %s TX requested: target=%.2f C, saved original=%.2f C; USB delivery unconfirmed",
             restore ? "restore" : "+1 C", target / 100.0f, original_k1_ / 100.0f);
    log_bytes_("TX requested (USB delivery unconfirmed)", command.frame.bytes.data(), command.frame.size);
    return true;
  }

  template<class Port, class IsMounted> void loop(Port &port, IsMounted mounted) {
    if (stopped_) return;
    const bool connected = mounted();
    if (connected != mounted_) {
      if (tx_buffers_pending_) halt_tx_("USB disconnected while TX outcome was unknown");
      buffer_.size = 0;
      session_.set_connected(connected);
      mounted_ = connected;
    }
    rx_fault_ = false;
    expire_(now_());
    // Bound a busy loop, but never transmit while unread CDC bytes remain.
    for (size_t read = 0; read < 4096 && port.available(); ) {
      uint8_t bytes[64];
      const auto count = std::min(size_t(64), size_t(port.available()));
      if (!port.read_array(bytes, count)) { rx_fault_ = true; break; }
      read += count;
      log_bytes_("RX stream", bytes, count);
      if (!connected) continue;  // Discard unmounted backlog, not fresh evidence.
      for (size_t i = 0; i < count; i++) feed_(bytes[i], now_());
    }
    if (rx_fault_) {
      buffer_.size = 0;
      session_.application_rx_fault(false);
    }
    confirm_k1_(now_());

    if (tx_buffers_pending_) {
      if (now_() - tx_requested_at_ >= protocol::TX_TIMEOUT_MS) {
        halt_tx_("90-second TX buffer deadline; no further application TX");
      } else {
        using Result = decltype(port.flush());
        const auto result = port.flush();
        if (result == Result::UART_FLUSH_RESULT_SUCCESS) {
          tx_buffers_pending_ = false;
          ESP_LOGI(TAG, "TX buffers drained; USB delivery remains unconfirmed");
        } else if (result != Result::UART_FLUSH_RESULT_TIMEOUT) {
          halt_tx_("Native CDC flush failed or cannot report buffer state");
        }
      }
    }

    uint32_t now = now_();
    session_.tick(now);
    if (setting_pending_ && now - setting_requested_at_ >= protocol::READBACK_TIMEOUT_MS) {
      setting_pending_ = false;
      ESP_LOGW(TAG, "K1 readback unconfirmed after 60s from request; no retry; original retained for manual restore");
    }
    const char *state = tx_halted_ ? "tx_halted_delivery_unknown" : tx_buffers_pending_ ? "tx_buffers_pending" :
                        session_.ready(now) ? "ready" : session_.recovery_status(now);
    if (std::strcmp(state, last_state_) != 0) {
      ESP_LOGI(TAG, "Acquisition: %s; report=0x%02X; retries=%u/10 in 10 min; USB delivery unconfirmed",
               state, session_.active_page, session_.recovery_retries);
      last_state_ = state;
    }
    if (tx_halted_ || tx_buffers_pending_ || setting_pending_ || rx_fault_ || buffer_.size || port.available() || !mounted()) return;
    protocol::Command command;
    if (!session_.next_recovery(command, now)) return;
    ESP_LOGD(TAG, "ACK 0x%02X prepared from the current valid report", unsigned(command.value));
    // As in service_recovery_(), logging does not authorize stale evidence.
    now = now_();
    if (port.available() || !mounted() ||
        std::strcmp(session_.recovery_status(now), "recovery_ready") != 0 ||
        !session_.recovery_evidence_current(uint8_t(command.value), now)) return;

    // UART write_array() is void: this is a request, not proof of acceptance or delivery.
    // Conservatively charge the existing cooldown/budget even if native CDC drops it.
    session_.recovery_submitted(command, now);
    session_.status = protocol::CommandStatus::DELIVERY_UNKNOWN;
    tx_requested_at_ = now;
    tx_buffers_pending_ = true;
    awaiting_observation_ = true;
    port.write_array(command.frame.bytes.data(), command.frame.size);
    log_bytes_("TX requested (USB delivery unconfirmed)", command.frame.bytes.data(), command.frame.size);
  }

 private:
  static constexpr const char *TAG = "native_acquisition";
  // Same incomplete-frame timeout as protocol::Framer::expire(). No USB packet boundaries are invented.
  static constexpr uint32_t STREAM_TIMEOUT_MS = 1500;
  protocol::Session session_;
  protocol::Frame buffer_;
  uint32_t last_byte_at_{0}, tx_requested_at_{0};
  bool mounted_{false}, stopped_{false}, rx_fault_{false}, tx_halted_{false};
  bool tx_buffers_pending_{false}, awaiting_observation_{false};
  bool original_k1_saved_{false}, setting_pending_{false}, restoring_k1_{false};
  uint16_t original_k1_{0};
  uint32_t setting_requested_at_{0}, setting_requested_sequence_{0};
  protocol::Command setting_command_{};
  const char *last_state_{""};

  static uint32_t now_() { return uint32_t(esp_timer_get_time() / 1000); }
  void confirm_k1_(uint32_t now) {
    if (!setting_pending_ || !session_.available(now) || session_.report_sequence <= setting_requested_sequence_ ||
        session_.report_at - setting_requested_at_ >= protocol::READBACK_TIMEOUT_MS ||
        !protocol::matches(setting_command_, session_.report)) return;
    setting_pending_ = false;
    ESP_LOGI(TAG, "K1 %s confirmed by subsequent matching report 0x21: %.2f C; USB delivery remains unconfirmed",
             restoring_k1_ ? "restore" : "+1 C", session_.report.setpoints[0] / 100.0f);
    if (restoring_k1_) original_k1_saved_ = false;
  }
  static void log_bytes_(const char *label, const uint8_t *bytes, size_t count) {
    for (size_t offset = 0; offset < count; offset += 32) {
      char hex[97]{};
      const auto n = std::min(size_t(32), count - offset);
      for (size_t i = 0; i < n; i++) std::snprintf(hex + i * 3, 4, "%02X ", bytes[offset + i]);
      ESP_LOGD(TAG, "%s +%03u: %s", label, unsigned(offset), hex);
    }
  }
  void halt_tx_(const char *reason) {
    tx_halted_ = true;
    tx_buffers_pending_ = false;
    ESP_LOGW(TAG, "%s; delivery unknown; native USB stack left untouched", reason);
  }
  void expire_(uint32_t now) {
    if (buffer_.size && now - last_byte_at_ > STREAM_TIMEOUT_MS) {
      ESP_LOGW(TAG, "RX incomplete stream frame expired");
      buffer_.size = 0;
      rx_fault_ = true;
    }
  }
  void drop_(size_t count) {
    std::memmove(buffer_.bytes.data(), buffer_.bytes.data() + count, buffer_.size - count);
    buffer_.size -= count;
  }
  void feed_(uint8_t byte, uint32_t now) {
    buffer_.bytes[buffer_.size++] = byte;
    last_byte_at_ = now;
    while (buffer_.size) {
      const auto *p = buffer_.bytes.data();
      if (p[0] != 0xFA && p[0] != 0xFF) { drop_(1); continue; }
      if (buffer_.size < 2) return;
      if (p[1] != 0xFD) { drop_(1); continue; }
      if (buffer_.size < 3) return;
      const size_t size = p[2];
      if (size < 7 || (buffer_.size >= 4 && p[3] != 0xFF)) {
        ESP_LOGW(TAG, "RX invalid stream header/length");
        rx_fault_ = true; drop_(1); continue;
      }
      if (buffer_.size < size) return;
      if (!protocol::valid_frame(p, size)) {
        ESP_LOGW(TAG, "RX invalid terminator/checksum; discarded declared frame");
        rx_fault_ = true; drop_(size); continue;
      }
      protocol::Frame frame = buffer_;
      frame.size = size;
      protocol::Report21 report;
      if (frame.opcode() == 0x21 && !protocol::decode21(frame, report)) {
        ESP_LOGW(TAG, "RX invalid report 0x21 length/signature");
        rx_fault_ = true;
      } else {
        session_.observe(frame, now);
        ESP_LOGI(TAG, "RX valid report 0x%02X length=%u", frame.opcode(), frame.size);
        if (frame.opcode() == 0x21) {
          ESP_LOGI(TAG, "K1 report 0x21 readback=%.2f C", report.setpoints[0] / 100.0f);
        }
        if (awaiting_observation_) {
          ESP_LOGI(TAG, "Report observed after TX request; not a USB delivery confirmation");
          awaiting_observation_ = false;
        }
      }
      drop_(size);
    }
  }
};

inline Acquisition acquisition;
}  // namespace aldes_native_cdc_experiment
