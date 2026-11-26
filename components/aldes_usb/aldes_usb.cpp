// SPDX-License-Identifier: Apache-2.0
#include "aldes_usb.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#ifdef USE_CONTROLLER_REGISTRY
#include "esphome/core/controller_registry.h"
#endif
#include "nvs.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace esphome::aldes_usb {
static const char *const TAG = "aldes_usb";
using namespace protocol;

void ObservedSensor::invalidate() {
  state = NAN; set_has_state(false);
  callback_.call(NAN);
#ifdef USE_CONTROLLER_REGISTRY
  ControllerRegistry::notify_sensor_update(this);
#endif
}
void ObservedTextSensor::invalidate() {
  state.clear(); set_has_state(false);
  callback_.call(state);
#ifdef USE_CONTROLLER_REGISTRY
  ControllerRegistry::notify_text_sensor_update(this);
#endif
}

climate::ClimateTraits ZoneClimate::traits() {
  climate::ClimateTraits t;
  // Target-only control. The current global air mode is reflected in state;
  // no selectable HVAC modes (especially no individual OFF) are advertised.
  t.set_supported_modes({});
  t.add_feature_flags(climate::CLIMATE_SUPPORTS_CURRENT_TEMPERATURE);
  t.set_visual_min_temperature(16); t.set_visual_max_temperature(30); t.set_visual_temperature_step(0.5f);
  return t;
}
void ZoneClimate::control(const climate::ClimateCall &call) {
  if (call.get_mode().has_value() || call.get_preset().has_value() || !call.get_custom_preset().empty()) {
    ESP_LOGW(TAG, "Zone HVAC modes are read-only; use the global air mode select"); return;
  }
  if (call.get_target_temperature().has_value()) parent_->request_setpoint(zone_, *call.get_target_temperature());
}
void ZoneClimate::observed(const Report21 *r, float temperature) {
  if (r == nullptr || r->air > 8) {
    current_temperature = target_temperature = NAN;
    set_has_state(false);
    state_callback_.call(*this);
#ifdef USE_CONTROLLER_REGISTRY
    ControllerRegistry::notify_climate_update(this);
#endif
    return;
  }
  current_temperature = temperature;
  target_temperature = r->setpoints[zone_] > 0 && r->setpoints[zone_] <= 3500 ? r->setpoints[zone_] / 100.0f : NAN;
  mode = r->air == 0 ? climate::CLIMATE_MODE_OFF : r->air < 5 ? climate::CLIMATE_MODE_HEAT : climate::CLIMATE_MODE_COOL;
  // No action / louver position is inferred from mode or temperature.
  publish_state();
}
void SetpointNumber::control(float value) { parent_->request_setpoint(zone_, value); }
void SetpointNumber::invalidate() {
  state = NAN; set_has_state(false); state_callback_.call(NAN);
#if defined(USE_CONTROLLER_REGISTRY) && defined(USE_NUMBER)
  ControllerRegistry::notify_number_update(this);
#endif
}
void ModeSelect::control(const std::string &value) {
  const auto index = index_of(value);
  if (index.has_value()) parent_->request_mode(ecs_, uint8_t(*index));
}
void ModeSelect::invalidate() {
  set_has_state(false); state_callback_.call(active_index_);
#ifdef USE_CONTROLLER_REGISTRY
  ControllerRegistry::notify_select_update(this);
#endif
}
void VacationClearButton::press_action() { parent_->request_vacation_clear(); }
void ReconnectUSBButton::press_action() { parent_->request_usb_reconnect(); }
void ResetUSBButton::press_action() { parent_->request_usb_reset(); }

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
  if (nvs_open("aldes_usb", NVS_READWRITE, &handle) != ESP_OK) { persistence_ok_ = false; return false; }
  Budget budget{}; budget.used = session_.used_pages; budget.attempts = session_.recovery_attempts; budget.restarts = usb_restarts_;
  esp_err_t result = nvs_set_blob(handle, "budget", &budget, sizeof(budget));
  if (result == ESP_OK) result = nvs_commit(handle);
  nvs_close(handle);
  if (result != ESP_OK) { persistence_ok_ = false; session_.block_recovery(); return false; }
  saved_used_ = budget.used; saved_attempts_ = budget.attempts; return true;
}
void AldesUSB::setup() {
  session_.set_options(allow_writes_ && !diagnostic_mode_, automatic_recovery_);
  persistence_ok_ = load_budget_();
  if (!persistence_ok_) { session_.set_options(false, false); ESP_LOGE(TAG, "Recovery budget unavailable; all transmissions disabled"); }
  framer_.set_callback(frame_callback_, this);
  if (!usb::start()) { ESP_LOGE(TAG, "TinyUSB driver installation failed"); mark_failed(); return; }
  transport_generation_ = usb::generation();
  publish_(millis()); publish_diagnostics_(millis());
}
void AldesUSB::on_shutdown() {
  shutting_down_ = true; session_.transport_fault(); usb::stop();
}
void AldesUSB::dump_config() {
  ESP_LOGCONFIG(TAG, "Aldes USB: ConnectBox 0483:5740, native GPIO19/20, ESP-IDF");
  ESP_LOGCONFIG(TAG, "  Diagnostic: %s; settings writes: %s; bounded recovery: %s", YESNO(diagnostic_mode_),
                YESNO(allow_writes_ && !diagnostic_mode_), YESNO(automatic_recovery_));
  ESP_LOGCONFIG(TAG, "  Zone temperatures use the PAC report unless an external sensor is configured");
  ESP_LOGCONFIG(TAG, "  Reset USB stack: full esp_tinyusb cycle, 1 s off, shared durable 3/hour budget");
  ESP_LOGCONFIG(TAG, "  USB enumeration tracing enabled; diagnostic Reconnect USB uses a 1 s soft detach");
}
bool AldesUSB::request_usb_reconnect() {
  if (!diagnostic_mode_ || allow_writes_ || shutting_down_ || restart_waiting_ ||
      usb_reset_phase_ != USBResetPhase::IDLE || session_.pending() ||
      !usb::request_reconnect()) {
    ESP_LOGW(TAG, "Reconnect USB refused: requires diagnostic/read-only mode and an idle, running USB stack");
    return false;
  }
  // Invalidate immediately, even if the host never observes the pull-up change.
  session_.set_mounted(false); framer_.reset();
  publish_(millis()); publish_diagnostics_(millis());
  ESP_LOGI(TAG, "Reconnect USB requested; no application frame will be sent by this action");
  return true;
}
bool AldesUSB::request_usb_reset() {
  if (!diagnostic_mode_ || allow_writes_ || shutting_down_ || restart_waiting_ ||
      usb_reset_phase_ != USBResetPhase::IDLE || session_.pending() || !usb::idle() ||
      !persistence_ok_ || usb_restarts_ >= 3) {
    ESP_LOGW(TAG, "Reset USB stack refused: requires diagnostic/read-only, idle stack and available persistent restart budget");
    return false;
  }
  // Reserve before touching the driver. This shares the existing restart cap;
  // failure or reboot must not restore an attempt or replay application data.
  usb_restarts_++;
  if (!save_budget_()) {
    ESP_LOGE(TAG, "Reset USB stack refused: restart reservation could not be persisted");
    publish_diagnostics_(millis());
    return false;
  }
  usb_reset_phase_ = USBResetPhase::STOP_QUEUED;
  session_.set_mounted(false); framer_.reset();
  publish_(millis()); publish_diagnostics_(millis());
  ESP_LOGI(TAG, "FULL USB @%lu requested; reserved restart %u/3; no application frame, no replay",
           (unsigned long) millis(), usb_restarts_);
  return true;
}
void AldesUSB::service_usb_reset_() {
  // Called only from the ESPHome loop, never from the task that uninstall deletes.
  if (usb_reset_phase_ == USBResetPhase::STOP_QUEUED) {
    ESP_LOGI(TAG, "FULL USB @%lu tinyusb_driver_uninstall begin", (unsigned long) millis());
    if (!usb::stop()) {
      usb_reset_phase_ = USBResetPhase::FAILED;
      ESP_LOGE(TAG, "FULL USB @%lu uninstall failed; no reinstall or retry", (unsigned long) millis());
      publish_diagnostics_(millis()); mark_failed();
      return;
    }
    // Start the interval after successful teardown, not at the button press.
    usb_reset_stopped_at_ = millis();
    usb_reset_phase_ = USBResetPhase::OFF;
    ESP_LOGI(TAG, "FULL USB @%lu driver uninstalled; USB off for at least 1000 ms", (unsigned long) usb_reset_stopped_at_);
  }
  if (usb_reset_phase_ != USBResetPhase::OFF || millis() - usb_reset_stopped_at_ < 1000) return;
  ESP_LOGI(TAG, "FULL USB @%lu tinyusb_driver_install begin (DCD Slave/IRQ)", (unsigned long) millis());
  if (!usb::start(true)) {
    usb_reset_phase_ = USBResetPhase::FAILED;
    ESP_LOGE(TAG, "FULL USB @%lu install failed; no retry", (unsigned long) millis());
    publish_diagnostics_(millis()); mark_failed();
    return;
  }
  usb_reset_phase_ = USBResetPhase::IDLE;
  ESP_LOGI(TAG, "FULL USB @%lu driver installed; waiting for new host enumeration", (unsigned long) millis());
  publish_diagnostics_(millis());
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
void AldesUSB::frame_callback_(void *context, const Frame &frame) { static_cast<AldesUSB *>(context)->on_frame_(frame); }
void AldesUSB::on_frame_(const Frame &frame) {
  session_.observe(frame, frame_at_);
  ESP_LOGD(TAG, "RX page=0x%02X length=%u valid; reports21=%lu", frame.opcode(), frame.size,
           static_cast<unsigned long>(session_.report_sequence));
  if (raw_logging_) {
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
  session_.transport_fault(); session_.set_mounted(false); framer_.reset();
  if (!usb::stop()) {
    ESP_LOGE(TAG, "USB controller shutdown failed; restart disabled"); mark_failed(); return;
  }
  restart_waiting_ = true; stopped_at_ = now;
  ESP_LOGW(TAG, "USB transfer aborted; delivery unknown; no replay. USB restart in 30 s");
}
void AldesUSB::loop() {
  if (shutting_down_) return;
  service_usb_reset_();
  const uint32_t now = millis();
  usb::service_reconnect(now);
  usb::service_diagnostics();
  log_usb_traces_();
  if (usb_reset_phase_ != USBResetPhase::IDLE) return;
  if (now - budget_window_ >= 3600000) {
    budget_window_ = now; usb_restarts_ = 0;
    // Session::tick resets its independent recovery counter on the same window.
    session_.tick(now); save_budget_();
  }
  if (restart_waiting_ && now - stopped_at_ >= 30000 && persistence_ok_ && usb_restarts_ < 3) {
    usb_restarts_++;
    if (!save_budget_()) return;
    restart_waiting_ = false;
    if (!usb::start()) { ESP_LOGE(TAG, "USB restart failed"); mark_failed(); return; }
    ESP_LOGI(TAG, "USB restarted without replaying a command");
  }
  const bool was_pending = session_.pending();
  const uint32_t generation = usb::generation();
  if (transport_generation_ != generation) {
    transport_generation_ = generation;
    session_.set_mounted(false); framer_.reset();
  }
  session_.set_mounted(usb::mounted());
  if (was_pending && session_.status == CommandStatus::DELIVERY_UNKNOWN) {
    // Suspend/cable removal may not reset the controller. Remove a previously
    // armed IN packet now, so a later host resume cannot deliver an old request.
    cancel_transport_(now);
  }
  const auto stats = usb::stats();
  const uint32_t errors = stats.rx_errors + stats.rearm_errors;
  if (stats.overflows != seen_overflows_ || errors != seen_errors_) {
    seen_overflows_ = stats.overflows; seen_errors_ = errors;
    session_.transport_fault(); framer_.reset();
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
      framer_.feed_packet(event.data, event.size, event.at);
      if (framer_.invalid + framer_.truncated != failures) {
        session_.transport_fault();
        if (session_.status == CommandStatus::DELIVERY_UNKNOWN) { cancel_transport_(now); break; }
      }
    } else if (event.kind == usb::EventKind::RESET) {
      const bool pending_before_reset = session_.pending();
      framer_.reset(); session_.set_mounted(false); session_.set_mounted(usb::mounted());
      if (pending_before_reset && session_.status == CommandStatus::DELIVERY_UNKNOWN) { cancel_transport_(now); break; }
    } else if (event.kind == usb::EventKind::TX_DONE) {
      session_.delivered(true, event.at);
      ESP_LOGI(TAG, "USB delivery complete; settings still require a new matching report21");
    } else if (event.kind == usb::EventKind::TX_FAILED || event.kind == usb::EventKind::RX_ERROR) {
      session_.delivered(false, event.at); cancel_transport_(now); break;
    }
  }
  framer_.expire(now); session_.tick(now);
  if (session_.usb_timed_out(now)) cancel_transport_(now);
  Command recovery;
  if (!usb::reconnecting() && persistence_ok_ && session_.next_recovery(recovery, now)) {
    if (!save_budget_()) { session_.delivered(false, now); }
    else if (!session_.recovery_evidence_current(uint8_t(recovery.value), millis()) || usb::pending_events() ||
             usb::generation() != transport_generation_) {
      // NVS may have blocked or a newer USB event may have arrived. Consume
      // the durable reservation without sending on stale/unprocessed evidence.
      session_.delivered(false, millis());
    }
    else if (!usb::submit(recovery.frame.bytes.data(), recovery.frame.size)) { session_.delivered(false, now); }
    else ESP_LOGI(TAG, "Reserved recovery page 0x%02X, attempt %u/10", unsigned(recovery.value), session_.recovery_attempts);
  }
  if (persistence_ok_ && (saved_used_ != session_.used_pages || saved_attempts_ != session_.recovery_attempts)) save_budget_();
  if (now - last_publish_ >= 1000 || session_.available(now) != published_available_) { publish_(now); last_publish_ = now; }
  if (now - last_diagnostics_ >= 1000) { publish_diagnostics_(now); last_diagnostics_ = now; }
}
void AldesUSB::request_setpoint(uint8_t zone, float temperature) {
  Command command;
  if (zone >= 6 || !zones_[zone].enabled || !setpoint_command(zone, temperature, command)) {
    session_.reject(); ESP_LOGW(TAG, "Invalid setpoint request (K1-K6, 16-30 C, 0.5 C step only)"); return;
  }
  request_(command);
}
void AldesUSB::request_mode(bool ecs, uint8_t mode) {
  Command command;
  if ((ecs && ecs_ == nullptr) || !(ecs ? ecs_command(mode, command) : air_command(mode, command))) {
    session_.reject(); return;
  }
  request_(command);
}
void AldesUSB::request_vacation_clear() { request_(vacation_clear_command()); }
void AldesUSB::request_(const Command &command) {
  const uint32_t now = millis();
  // Check live transport as well as session state; API requests can arrive between loops.
  if (shutting_down_ || !persistence_ok_ || !usb::mounted() || usb::pending_events() || usb::generation() != transport_generation_ ||
      !session_.begin(command, now)) {
    session_.reject(); ESP_LOGW(TAG, "Settings request rejected: diagnostic/read-only, stale, not ready, or busy"); return;
  }
  if (!usb::submit(command.frame.bytes.data(), command.frame.size)) session_.delivered(false, now);
  ESP_LOGI(TAG, "Settings request kind=%u zone=%u value=%u: %s", unsigned(command.kind), command.zone + 1, command.value,
           command_status_name(session_.status));
  publish_diagnostics_(now);
}

static std::string date_string(uint32_t raw) {
  if (raw == 0) return "none";
  FatDateTime date{};
  if (!decode_fat_datetime(raw, date)) return "invalid";
  char value[32];
  std::snprintf(value, sizeof(value), "%04u-%02u-%02uT%02u:%02u:%02u", unsigned(date.year), unsigned(date.month),
                unsigned(date.day), unsigned(date.hour), unsigned(date.minute), unsigned(date.second));
  return value;
}
void AldesUSB::publish_(uint32_t now) {
  const bool available = session_.available(now);
  const Report21 *r = available ? &session_.report : nullptr;
  published_available_ = available;
  for (size_t i = 0; i < 6; i++) {
    auto &z = zones_[i];
    float temperature = z.temperature != nullptr
        ? (z.temperature->has_state() ? z.temperature->state : NAN)
        : (r != nullptr && r->candidate_valid[i] ? r->candidates[i] / 100.0f : NAN);
    if (z.climate != nullptr) z.climate->observed(r, temperature);
    if (z.number != nullptr) {
      if (r != nullptr && r->setpoints[i] > 0 && r->setpoints[i] <= 3500) z.number->publish_state(r->setpoints[i] / 100.0f);
      else z.number->invalidate();
    }
    if (z.report_temperature != nullptr) {
      if (r != nullptr && r->candidate_valid[i]) z.report_temperature->publish_state(r->candidates[i] / 100.0f);
      else z.report_temperature->invalidate();
    }
  }
  if (air_ != nullptr) { if (r != nullptr && r->air <= 8) air_->publish_state(size_t(r->air)); else air_->invalidate(); }
  if (ecs_ != nullptr) { if (r != nullptr && r->ecs <= 2) ecs_->publish_state(size_t(r->ecs)); else ecs_->invalidate(); }
  if (ecs_level_ != nullptr) {
    if (r != nullptr && r->ecs_level <= 100) ecs_level_->publish_state(r->ecs_level);
    else ecs_level_->invalidate();
  }
  if (vacation_ != nullptr) {
    if (r != nullptr) vacation_->publish_state("departure=" + date_string(r->departure) + "; return=" + date_string(r->return_date));
    else vacation_->invalidate();
  }
}
void AldesUSB::publish_diagnostics_(uint32_t now) {
  const auto stats = usb::stats();
  const float values[] = {session_.report_sequence ? session_.age(now) / 1000.0f : NAN, float(stats.rx_packets), float(framer_.valid),
      float(framer_.invalid + framer_.truncated), float(stats.rx_errors + stats.rearm_errors), float(stats.overflows),
      float(stats.get_lc), float(stats.set_lc), float(stats.set_cls), float(stats.send_break), float(session_.recovery_attempts),
      float(stats.device_descriptors), float(stats.configuration_descriptors), float(stats.string_descriptors),
      float(stats.trace_drops), float(stats.bus_resets)};
  for (size_t i = 0; i < diagnostic_sensors_.size(); i++) if (diagnostic_sensors_[i] != nullptr) diagnostic_sensors_[i]->publish_state(values[i]);
  const bool flags[] = {usb::mounted(), session_.available(now), session_.pending()};
  for (size_t i = 0; i < diagnostic_binary_.size(); i++) if (diagnostic_binary_[i] != nullptr) diagnostic_binary_[i]->publish_state(flags[i]);
  const char *status = !persistence_ok_ ? "persistence_error_tx_disabled" :
      usb_reset_phase_ == USBResetPhase::FAILED ? "usb_reset_failed" :
      usb_reset_phase_ != USBResetPhase::IDLE ? "usb_resetting" :
      restart_waiting_ && usb_restarts_ >= 3 ? "usb_restart_budget_exhausted" : restart_waiting_ ? "usb_off_restart_pending" :
      usb::reconnecting() ? "usb_reconnecting" :
      !usb::mounted() ? "usb_not_mounted" : session_.recovery_blocked ? "recovery_blocked" :
      session_.ready(now) ? (diagnostic_mode_ || !allow_writes_ ? "ready_read_only" : "ready") :
      session_.available(now) ? "waiting_three_reports" : "waiting_report21";
  if (diagnostic_text_[0] != nullptr) diagnostic_text_[0]->publish_state(status);
  if (diagnostic_text_[1] != nullptr) {
    char page[8]; std::snprintf(page, sizeof(page), "0x%02X", session_.active_page);
    diagnostic_text_[1]->publish_state(session_.active_page ? page : "none");
  }
  if (diagnostic_text_[2] != nullptr) diagnostic_text_[2]->publish_state(command_status_name(session_.status));
}
}  // namespace esphome::aldes_usb
