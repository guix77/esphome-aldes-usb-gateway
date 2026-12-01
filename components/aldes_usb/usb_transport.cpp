// SPDX-License-Identifier: Apache-2.0
// Custom class driver adapted from Aldes Pilot Community (2026 kikisarem).
// RP2040 registers, polling loop, TCP gate and netlog have been replaced by
// ESP-IDF's TinyUSB task, bounded queues and deferred submission.
#include "usb_transport.h"
#include "usb_descriptors.h"
// Profile guards must also work when ESPHome disables precompiled headers.
#include "esphome/core/defines.h"
#include <atomic>
#include <cstring>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "esp_timer.h"
#include "tinyusb.h"
#include "tinyusb_default_config.h"
#include "tusb.h"
#include "class/cdc/cdc.h"
#include "device/usbd_pvt.h"
#include "device/dcd.h"
#include "esp_intr_alloc.h"
#include "soc/periph_defs.h"
#include "soc/usb_dwc_struct.h"

#if CFG_TUD_CDC
#error "aldes_usb requires CFG_TUD_CDC=0; the standard CDC driver changes line coding"
#endif

namespace esphome::aldes_usb::usb {
namespace {
QueueHandle_t events{nullptr};
QueueHandle_t traces{nullptr};  // Independent queue: trace loss must not invalidate PAC data.
std::atomic<uint32_t> bus_generation{0}, rx_packets{0}, rx_errors{0}, rearm_errors{0}, overflows{0};
std::atomic<uint32_t> event_continuity{0};
std::atomic<uint32_t> get_lc{0}, set_lc{0}, set_cls{0}, send_break{0}, other_control{0};
struct EnumerationCounters {
  uint32_t device_descriptors{0}, configuration_descriptors{0}, string_descriptors{0}, trace_drops{0}, bus_resets{0};
};
EnumerationCounters enumeration{};
portMUX_TYPE trace_mux = portMUX_INITIALIZER_UNLOCKED;
std::atomic<uint8_t> installed{0}, tx_phase{0};  // idle / deferred / armed
std::atomic<bool> detailed_tracing{false};
enum ReconnectPhase : uint8_t { IDLE, DISCONNECT_QUEUED, DISCONNECTED, CONNECT_QUEUED };
std::atomic<uint8_t> reconnect_phase{IDLE}, require_new_mount{0};
std::atomic<uint8_t> attached_since_start{0};
std::atomic<uint32_t> disconnected_at{0};
uint8_t ep_out{0}, ep_in{0};  // USB task only
alignas(4) uint8_t out_buf[64]{};
alignas(4) uint8_t tx_buf[256]{};
alignas(4) uint8_t line_coding[7]{};  // Always zeros, including after SET_LINE_CODING.
alignas(4) uint8_t set_lc_buf[8]{};
uint16_t tx_size{0};
uint32_t tx_generation{0};
bool tx_zlp{false};
uint32_t now_ms() { return uint32_t(esp_timer_get_time() / 1000); }

void increment_trace_counter(uint32_t &counter, bool in_isr) {
  // Xtensa's std::atomic<uint32_t> is not always lock-free. Use the explicit
  // FreeRTOS ISR/task critical-section APIs, and hold the mux only for ++.
  if (in_isr) portENTER_CRITICAL_ISR(&trace_mux); else portENTER_CRITICAL(&trace_mux);
  counter++;
  if (in_isr) portEXIT_CRITICAL_ISR(&trace_mux); else portEXIT_CRITICAL(&trace_mux);
}

void queue_trace(const Trace &event, bool in_isr) {
  if (traces == nullptr) return;
  const auto result = in_isr ? xQueueSendFromISR(traces, &event, nullptr) : xQueueSend(traces, &event, 0);
  if (result != pdTRUE) increment_trace_counter(enumeration.trace_drops, in_isr);
}

void trace(Trace &event, bool in_isr = false) {
  event.at = now_ms();
  queue_trace(event, in_isr);
}
void trace(Trace &&event, bool in_isr = false) { trace(event, in_isr); }

// ESP32-S3 register layout from ESP-IDF 5.5.6; bit positions match the pinned
// TinyUSB DWC2 implementation. Status reads do not acknowledge any interrupt.
constexpr uint32_t USB_RESET = 1U << 12, ENUM_DONE = 1U << 13;
constexpr uint32_t BUS_IRQS = USB_RESET | ENUM_DONE | (1U << 11) | (1U << 31) | (1U << 2);
constexpr uint32_t IN_IRQ = 1U << 18, OUT_IRQ = 1U << 19, RX_FIFO_IRQ = 1U << 4;
constexpr uint32_t EP0_IRQ_BUDGET = 32;
struct DiagnosticState {
  uint32_t reset_id{0}, reset_at{0};
  uint8_t poll_stage{0};
};
DiagnosticState diagnostic{};  // ISR/main-loop sharing protected by trace_mux.
uint32_t ep0_irq_count{0};  // USB interrupt only; reset for each raw USBRST.
intr_handler_t original_usb_irq{nullptr};
void *original_usb_irq_arg{nullptr};

void read_ep0(EP0Snapshot &s, uint32_t reset_id, uint32_t active) {
  const auto &r = USB_DWC;
  s.reset_id = reset_id; s.active = active;
  // GRXSTSR is the non-popping peek; never read GRXSTSP or FIFO data.
  if (active & RX_FIFO_IRQ) s.rx_status = r.grxstsr_reg.val;
  s.gintsts = r.gintsts_reg.val; s.gintmsk = r.gintmsk_reg.val;
  s.gahbcfg = r.gahbcfg_reg.val; s.gusbcfg = r.gusbcfg_reg.val;
  s.gsnpsid = r.gsnpsid_reg.val; s.ghwcfg2 = r.ghwcfg2_reg.val;
  s.dcfg = r.dcfg_reg.val; s.dctl = r.dctl_reg.val; s.dsts = r.dsts_reg.val;
  s.daint = r.daint_reg.val; s.daintmsk = r.daintmsk_reg.val;
  s.doepmsk = r.doepmsk_reg.val; s.diepmsk = r.diepmsk_reg.val;
  s.out_ctl = r.doepctl0_reg.val; s.out_int = r.doepint0_reg.val;
  s.out_size = r.doeptsiz0_reg.val; s.out_dma = r.doepdma0_reg.val;
  s.in_ctl = r.diepctl0_reg.val; s.in_int = r.diepint0_reg.val;
  s.in_size = r.dieptsiz0_reg.val; s.in_dma = r.diepdma0_reg.val;
}

void diagnostic_usb_irq(void *) {
  const uint32_t active = USB_DWC.gintsts_reg.val & USB_DWC.gintmsk_reg.val;
  const bool bus = (active & BUS_IRQS) != 0;
  const uint32_t daint = USB_DWC.daint_reg.val & USB_DWC.daintmsk_reg.val;
  const bool ep0 = ((active & OUT_IRQ) && (daint & (1U << 16))) || ((active & IN_IRQ) && (daint & 1U));
  const bool rx_fifo = (active & RX_FIFO_IRQ) != 0;
  const bool observed = ep0 || rx_fifo;
  if (!bus && !observed) { original_usb_irq(original_usb_irq_arg); return; }
  if (!bus && ep0_irq_count > EP0_IRQ_BUDGET) { original_usb_irq(original_usb_irq_arg); return; }
  uint32_t reset_id;
  portENTER_CRITICAL_ISR(&trace_mux);
  if (active & USB_RESET) { diagnostic.reset_id++; ep0_irq_count = 0; }
  if (active & (USB_RESET | ENUM_DONE)) {
    diagnostic.reset_at = now_ms(); diagnostic.poll_stage = 1;
  }
  reset_id = diagnostic.reset_id;
  portEXIT_CRITICAL_ISR(&trace_mux);
  const bool limited = !bus && observed && ep0_irq_count == EP0_IRQ_BUDGET;
  const bool record = bus || (observed && ep0_irq_count < EP0_IRQ_BUDGET);
  if (!bus && observed && ep0_irq_count <= EP0_IRQ_BUDGET) ep0_irq_count++;
  Trace before{};
  if (record) {
    before.kind = TraceKind::EP0_IRQ; before.at = now_ms();
    read_ep0(before.ep0, reset_id, active);
  }
  // Always invoke the original callback exactly once, with its original argument.
  // Queue copies happen afterwards so they cannot delay its handling of SETUP.
  original_usb_irq(original_usb_irq_arg);
  Trace after{};
  if (active & (USB_RESET | ENUM_DONE)) {
    after.kind = TraceKind::EP0_AFTER_RESET; after.at = now_ms();
    read_ep0(after.ep0, reset_id, active);
  }
  if (record) queue_trace(before, true);
  if (active & (USB_RESET | ENUM_DONE)) queue_trace(after, true);
  if (limited) trace({TraceKind::EP0_LIMIT}, true);
}

void device_event(tinyusb_event_t *event, void *) {
  Trace entry{};
  switch (event->id) {
    case TINYUSB_EVENT_ATTACHED:
      attached_since_start.store(1);
      if (reconnect_phase.load() == IDLE) require_new_mount.store(0);
      entry.kind = TraceKind::MOUNT; break;
    case TINYUSB_EVENT_DETACHED: entry.kind = TraceKind::UNMOUNT; break;
    case TINYUSB_EVENT_SUSPENDED:
      entry.kind = TraceKind::SUSPEND; entry.value = event->suspended.remote_wakeup; break;
    case TINYUSB_EVENT_RESUMED: entry.kind = TraceKind::RESUME; break;
    default: return;
  }
  trace(entry);
}

void push(EventKind kind, const uint8_t *p = nullptr, uint8_t n = 0, bool initial_reset = false) {
  Event event{}; event.kind = kind; event.at = now_ms(); event.generation = bus_generation.load(); event.size = n;
  event.continuity = event_continuity.fetch_add(1);
  event.initial_reset = initial_reset;
  if (p != nullptr && n) std::memcpy(event.data, p, n);
  if (events == nullptr || xQueueSend(events, &event, 0) != pdTRUE) overflows.fetch_add(1);
}
void reset(uint8_t) {
  ep_in = ep_out = 0;
  bus_generation.fetch_add(1);
  // A deferred request still owns tx_buf until its callback rejects the old generation.
  if (tx_phase.load() == 2) tx_phase.store(0);
  push(EventKind::RESET, nullptr, 0, !attached_since_start.load());
  trace({TraceKind::CLASS_RESET});
}
void init() { ep_in = ep_out = 0; }
bool deinit() { reset(0); return true; }

uint16_t open(uint8_t rhport, const tusb_desc_interface_t *itf, uint16_t max_len) {
  const auto *p = reinterpret_cast<const uint8_t *>(itf);
  // No IAD and no built-in CDC association: open each interface separately.
  // Consuming both here leaves data interface 1 without control-request routing.
  if (itf->bInterfaceClass == TUSB_CLASS_CDC_DATA) {
    if (itf->bInterfaceNumber != 1 || max_len < 23) return 0;
    if (!usbd_open_edpt_pair(rhport, p + 9, 2, TUSB_XFER_BULK, &ep_out, &ep_in)) return 0;
    if (!usbd_edpt_xfer(rhport, ep_out, out_buf, sizeof(out_buf), false)) { rearm_errors++; return 0; }
    return 23;
  }
  if (itf->bInterfaceNumber != 0 || itf->bInterfaceClass != TUSB_CLASS_CDC ||
      itf->bInterfaceSubClass != CDC_COMM_SUBCLASS_ABSTRACT_CONTROL_MODEL || max_len < 35) return 0;
  // Exact known descriptor layout: interface(9), functional descriptors(19), notification EP(7).
  const auto *notification = reinterpret_cast<const tusb_desc_endpoint_t *>(p + 28);
  if (!usbd_edpt_open(rhport, notification)) return 0;
  return 35;
}
bool control(uint8_t rhport, uint8_t stage, const tusb_control_request_t *r) {
  if (r->bmRequestType_bit.type != TUSB_REQ_TYPE_CLASS) return false;
  if (stage != CONTROL_STAGE_SETUP) return true;
  switch (r->bRequest) {
    case CDC_REQUEST_GET_LINE_CODING:
      get_lc++;
      return tud_control_xfer(rhport, r, line_coding, 7);
    case CDC_REQUEST_SET_LINE_CODING:
      set_lc++;
      return tud_control_xfer(rhport, r, set_lc_buf, 7);
    case CDC_REQUEST_SET_CONTROL_LINE_STATE:
      set_cls++;
      return tud_control_status(rhport, r);
    case CDC_REQUEST_SEND_BREAK:
      send_break++;
      return tud_control_status(rhport, r);
    default:
      other_control++;
      return false;
  }
}
bool transfer(uint8_t rhport, uint8_t endpoint, xfer_result_t result, uint32_t size) {
  if (endpoint == ep_out) {
    if (result != XFER_RESULT_SUCCESS || size > 64) { rx_errors++; push(EventKind::RX_ERROR); }
    else { rx_packets++; push(EventKind::PACKET, out_buf, uint8_t(size)); }
    // Copy to the queue first, then rearm immediately. No logger, parser, network,
    // NVS or ESPHome publication may run on this timing-sensitive callback.
    if (!usbd_edpt_xfer(rhport, ep_out, out_buf, sizeof(out_buf), false)) { rearm_errors++; push(EventKind::RX_ERROR); }
  } else if (endpoint == ep_in && tx_phase.load() == 2) {
    if (result != XFER_RESULT_SUCCESS || size != (tx_zlp ? 0U : tx_size)) {
      tx_phase.store(0); push(EventKind::TX_FAILED);
    } else if (!tx_zlp && tx_size % 64 == 0) {
      tx_zlp = true;
      if (!usbd_edpt_xfer(rhport, ep_in, nullptr, 0, false)) { tx_phase.store(0); push(EventKind::TX_FAILED); }
    } else { tx_phase.store(0); push(EventKind::TX_DONE); }
  }
  return true;
}

void deferred_submit(void *) {
#if !defined(USE_ALDES_USB_APPLICATION_TX) || defined(USE_ALDES_USB_DISCOVERY) || defined(USE_ALDES_USB_TFLOW)
  tx_phase.store(0); push(EventKind::TX_FAILED); return;
#endif
  if (!installed.load() || tx_generation != bus_generation.load() || !tud_mounted() || tud_suspended() || ep_in == 0 ||
      !usbd_edpt_claim(0, ep_in)) {
    tx_phase.store(0); push(EventKind::TX_FAILED); return;
  }
  tx_phase.store(2); tx_zlp = false;
  if (!usbd_edpt_xfer(0, ep_in, tx_buf, tx_size, false)) {
    usbd_edpt_release(0, ep_in); tx_phase.store(0); push(EventKind::TX_FAILED);
  }
}

void deferred_disconnect(void *) {
  if (!installed.load() || reconnect_phase.load() != DISCONNECT_QUEUED) return;
  // No command may own the IN buffer. Never cancel or replay an application TX
  // as a side effect of this diagnostic button.
  if (tx_phase.load() != 0 || !tud_disconnect()) {
    trace({TraceKind::DISCONNECT_FAILED}); reconnect_phase.store(IDLE); return;
  }
  bus_generation.fetch_add(1);
  disconnected_at.store(now_ms());
  reconnect_phase.store(DISCONNECTED);
  trace({TraceKind::DISCONNECT});
}

void deferred_connect(void *) {
  if (!installed.load() || reconnect_phase.load() != CONNECT_QUEUED) return;
  const bool success = tud_connect();
  reconnect_phase.store(IDLE);
  // tud_disconnect/connect only change the pull-up; cached cfg_num can remain
  // nonzero. Require an actual new SET_CONFIGURATION/mount, not that old state.
  trace({success ? TraceKind::CONNECT : TraceKind::CONNECT_FAILED});
}
const usbd_class_driver_t driver = {
    .name = "ALDES_CB",
    .init = init,
    .deinit = deinit,
    .reset = reset,
    .open = open,
    .control_xfer_cb = control,
    .xfer_cb = transfer,
    .sof = nullptr,
};
}  // namespace

void set_detailed_tracing(bool enabled) {
  if (!installed.load()) detailed_tracing.store(enabled);
}
bool start(bool require_fresh_mount) {
  if (installed.load()) return true;
  if (events == nullptr) events = xQueueCreate(32, sizeof(Event));
  if (traces == nullptr) traces = xQueueCreate(64, sizeof(Trace));
  if (events == nullptr || traces == nullptr) return false;
  reconnect_phase.store(IDLE); require_new_mount.store(require_fresh_mount); attached_since_start.store(0);
  xQueueReset(events); tx_phase.store(0); bus_generation.fetch_add(1);
  static const char lang[] = {0x09, 0x04};
  static const char *strings[] = {lang, MANUFACTURER, PRODUCT, SERIAL};
  tinyusb_config_t config = TINYUSB_DEFAULT_CONFIG();
  config.port = TINYUSB_PORT_FULL_SPEED_0;
  // Descriptor says self-powered to match the original; physically the board
  // is bus-powered. No external VBUS divider or extra PCB is required.
  config.phy.self_powered = false;
  config.descriptor.device = reinterpret_cast<const tusb_desc_device_t *>(DEVICE_DESCRIPTOR);
  config.descriptor.string = strings;
  config.descriptor.string_count = 4;
  config.descriptor.full_speed_config = CONFIG_DESCRIPTOR;
  config.event_cb = device_event;
  if (tinyusb_driver_install(&config) != ESP_OK) return false;
  installed.store(1); return true;
}
bool stop() {
  portENTER_CRITICAL(&trace_mux); diagnostic.poll_stage = 0; portEXIT_CRITICAL(&trace_mux);
  reconnect_phase.store(IDLE); require_new_mount.store(0);
  if (!installed.exchange(0)) return true;
  // Uninstall stops the TinyUSB task and deinitializes the DWC2 controller;
  // merely clearing tx_phase would leave a packet available to a later IN poll.
  if (tinyusb_driver_uninstall() != ESP_OK) return false;
  // No interrupt can reschedule a snapshot now that the driver is gone.
  portENTER_CRITICAL(&trace_mux); diagnostic.poll_stage = 0; portEXIT_CRITICAL(&trace_mux);
  tx_phase.store(0); bus_generation.fetch_add(1); xQueueReset(events); return true;
}
bool submit(const uint8_t *data, size_t size) {
#if !defined(USE_ALDES_USB_APPLICATION_TX) || defined(USE_ALDES_USB_DISCOVERY) || defined(USE_ALDES_USB_TFLOW)
  (void)data; (void)size;
  return false;
#endif
  if (!mounted() || size == 0 || size > sizeof(tx_buf)) return false;
  uint8_t idle = 0;
  if (!tx_phase.compare_exchange_strong(idle, 1)) return false;
  tx_generation = bus_generation.load(); tx_size = uint16_t(size);
  std::memcpy(tx_buf, data, size);
  usbd_defer_func(deferred_submit, nullptr, false);
  return true;
}
bool pop(Event &event) { return events != nullptr && xQueueReceive(events, &event, 0) == pdTRUE; }
bool pending_events() { return events != nullptr && uxQueueMessagesWaiting(events) != 0; }
bool pop_trace(Trace &event) { return traces != nullptr && xQueueReceive(traces, &event, 0) == pdTRUE; }
bool request_reconnect() {
  if (!installed.load() || tx_phase.load() != 0) return false;
  uint8_t idle = IDLE;
  if (!reconnect_phase.compare_exchange_strong(idle, DISCONNECT_QUEUED)) return false;
  require_new_mount.store(1);
  usbd_defer_func(deferred_disconnect, nullptr, false);
  return true;
}
void service_reconnect(uint32_t now) {
  if (!installed.load() || reconnect_phase.load() != DISCONNECTED || now - disconnected_at.load() < 1000) return;
  uint8_t disconnected = DISCONNECTED;
  if (reconnect_phase.compare_exchange_strong(disconnected, CONNECT_QUEUED))
    usbd_defer_func(deferred_connect, nullptr, false);
}
void service_diagnostics() {
  if (!installed.load() || !detailed_tracing.load()) return;
  uint32_t reset_id = 0, elapsed = 0;
  bool due = false;
  portENTER_CRITICAL(&trace_mux);
  const uint8_t stage = diagnostic.poll_stage;
  if (stage != 0) {
    elapsed = now_ms() - diagnostic.reset_at;
    const uint32_t delay = stage == 1 ? 10 : stage == 2 ? 100 : 1000;
    if (elapsed >= delay) {
      reset_id = diagnostic.reset_id;
      diagnostic.poll_stage = stage == 3 ? 0 : stage + 1;
      due = true;
    }
  }
  portEXIT_CRITICAL(&trace_mux);
  if (due) {
    Trace entry{}; entry.kind = TraceKind::EP0_POLL;
    entry.value = elapsed > UINT16_MAX ? UINT16_MAX : uint16_t(elapsed);
    entry.at = now_ms(); read_ep0(entry.ep0, reset_id, 0);
    queue_trace(entry, false);
  }
}

bool reconnecting() { return reconnect_phase.load() != IDLE; }
bool mounted() {
  return installed.load() && !reconnecting() && !require_new_mount.load() && tud_mounted() && !tud_suspended();
}
bool running() { return installed.load(); }
bool idle() { return running() && !reconnecting() && tx_phase.load() == 0; }
uint32_t generation() { return bus_generation.load(); }
Stats stats() {
  portENTER_CRITICAL(&trace_mux);
  const auto counters = enumeration;
  portEXIT_CRITICAL(&trace_mux);
  return {rx_packets.load(), rx_errors.load(), rearm_errors.load(), overflows.load(),
          get_lc.load(), set_lc.load(), set_cls.load(), send_break.load(), other_control.load(),
          counters.device_descriptors, counters.configuration_descriptors, counters.string_descriptors, counters.trace_drops, counters.bus_resets};
}

// Called by a linker wrapper before the unchanged TinyUSB DCD dispatcher. This
// sees real SETUP requests even if enumeration fails before SET_CONFIGURATION.
// No logging or application work is allowed here: this can execute in an ISR.
void trace_dcd_event(const dcd_event_t *event, bool in_isr) {
  Trace entry{};
  if (event->event_id == DCD_EVENT_SETUP_RECEIVED) {
    const auto &request = event->setup_received;
    entry.kind = TraceKind::SETUP;
    entry.request_type = request.bmRequestType; entry.request = request.bRequest;
    entry.value = request.wValue; entry.index = request.wIndex; entry.length = request.wLength;
    if (request.bmRequestType == 0x80 && request.bRequest == TUSB_REQ_GET_DESCRIPTOR) {
      switch (request.wValue >> 8) {
        case TUSB_DESC_DEVICE: increment_trace_counter(enumeration.device_descriptors, in_isr); break;
        case TUSB_DESC_CONFIGURATION: increment_trace_counter(enumeration.configuration_descriptors, in_isr); break;
        case TUSB_DESC_STRING: increment_trace_counter(enumeration.string_descriptors, in_isr); break;
      }
    }
  } else if (event->event_id == DCD_EVENT_BUS_RESET) {
    entry.kind = TraceKind::BUS_RESET; entry.value = event->bus_reset.speed;
    increment_trace_counter(enumeration.bus_resets, in_isr);
  } else if (event->event_id == DCD_EVENT_UNPLUGGED) {
    entry.kind = TraceKind::UNPLUGGED;
  } else return;
  // Descriptor counts stay available without collecting every SETUP request.
  if (entry.kind != TraceKind::SETUP || detailed_tracing.load()) trace(entry, in_isr);
}
}  // namespace esphome::aldes_usb::usb

extern "C" void __real_dcd_event_handler(const dcd_event_t *event, bool in_isr);
extern "C" void __wrap_dcd_event_handler(const dcd_event_t *event, bool in_isr) {
  esphome::aldes_usb::usb::trace_dcd_event(event, in_isr);
  __real_dcd_event_handler(event, in_isr);
}

extern "C" const usbd_class_driver_t *usbd_app_driver_get_cb(uint8_t *count) {
  *count = 1;
  return &esphome::aldes_usb::usb::driver;
}

// The DWC2 port calls dcd_int_handler within its own translation unit, so a
// --wrap=dcd_int_handler hook is not reliable. Wrap its external allocation
// instead. Only the pinned FS0 device registration (role=1, port=0) is observed;
// every other registration is forwarded untouched, including IRAM handlers.
extern "C" esp_err_t __real_esp_intr_alloc(int, int, intr_handler_t, void *, intr_handle_t *);
extern "C" esp_err_t __wrap_esp_intr_alloc(int source, int flags, intr_handler_t handler, void *arg,
                                          intr_handle_t *ret_handle) {
  using namespace esphome::aldes_usb::usb;
  if (!detailed_tracing.load() || source != ETS_USB_INTR_SOURCE || flags != ESP_INTR_FLAG_LOWMED ||
      reinterpret_cast<uintptr_t>(arg) != 0x0100 || handler == nullptr)
    return __real_esp_intr_alloc(source, flags, handler, arg, ret_handle);
  original_usb_irq = handler; original_usb_irq_arg = arg;
  const auto result = __real_esp_intr_alloc(source, flags, diagnostic_usb_irq, arg, ret_handle);
  trace({result == ESP_OK ? TraceKind::IRQ_REGISTERED : TraceKind::IRQ_REGISTER_FAILED});
  return result;
}
