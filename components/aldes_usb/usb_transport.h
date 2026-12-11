// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>

namespace esphome::aldes_usb::usb {
enum class EventKind : uint8_t { PACKET, RESET, TX_DONE, TX_FAILED, RX_ERROR };
struct Event {
  EventKind kind{EventKind::PACKET};
  uint32_t at{0};
  uint32_t generation{0};
  // Assigned before enqueue, including failed enqueue attempts. Capture log
  // sequence numbers remain consumer-local and retain their existing format.
  uint32_t continuity{0};
  uint8_t size{0};
  bool initial_reset{false};
  uint8_t data[64]{};
};
struct Stats {
  uint32_t rx_packets{0}, rx_errors{0}, rearm_errors{0}, overflows{0};
  uint32_t trace_drops{0}, bus_resets{0};
};
enum class TraceKind : uint8_t { SETUP, BUS_RESET, UNPLUGGED, MOUNT, UNMOUNT, SUSPEND, RESUME,
                                 IRQ_REGISTERED, IRQ_REGISTER_FAILED, EP0_IRQ, EP0_AFTER_RESET, EP0_POLL, EP0_LIMIT, CLASS_RESET };
// Raw, read-only register snapshots. No FIFO-pop or DMA-buffer reads.
struct EP0Snapshot {
  uint32_t reset_id{0}, active{0}, rx_status{0};
  uint32_t gintsts{0}, gintmsk{0}, gahbcfg{0}, gusbcfg{0}, gsnpsid{0}, ghwcfg2{0};
  uint32_t dcfg{0}, dctl{0}, dsts{0}, daint{0}, daintmsk{0}, doepmsk{0}, diepmsk{0};
  uint32_t out_ctl{0}, out_int{0}, out_size{0}, out_dma{0};
  uint32_t in_ctl{0}, in_int{0}, in_size{0}, in_dma{0};
};
struct Trace {
  TraceKind kind{TraceKind::SETUP};
  uint32_t at{0};
  uint8_t request_type{0}, request{0};
  uint16_t value{0}, index{0}, length{0};
  EP0Snapshot ep0{};
};
// Configure before start(); ignored while the USB task owns transport state.
void set_inspirair_slave(uint8_t slave);
bool start(bool require_fresh_mount = false);
// Configure before start(); never replace a live interrupt handler.
void set_detailed_tracing(bool enabled);
bool stop();
// Optional lifetime bounds deferred delivery; zero preserves the T.One behavior.
bool submit(const uint8_t *data, size_t size, uint32_t max_defer_ms = 0);
bool pop(Event &out);
bool pending_events();
bool pop_trace(Trace &out);
void service_diagnostics();
bool mounted();
bool running();
bool idle();
uint32_t generation();
Stats stats();
}  // namespace esphome::aldes_usb::usb
