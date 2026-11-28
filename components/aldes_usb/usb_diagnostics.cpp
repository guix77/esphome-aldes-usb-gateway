// SPDX-License-Identifier: Apache-2.0
#include "usb_diagnostics.h"
#include "esphome/core/log.h"
#include <cstdio>
namespace esphome::aldes_usb {
static const char *const TAG = "aldes_usb";
void log_usb_traces() {
  usb::Trace trace;
  for (size_t count = 0; count < 64 && usb::pop_trace(trace); count++) {
    const unsigned long at = trace.at;
    switch (trace.kind) {
      case usb::TraceKind::SETUP:
        if (trace.request_type == 0x80 && trace.request == 6) {
          const char *type = trace.value >> 8 == 1 ? "device" : trace.value >> 8 == 2 ? "configuration" :
                             trace.value >> 8 == 3 ? "string" : "other";
          ESP_LOGD(TAG, "ENUM @%lu GET_DESCRIPTOR %s type=0x%02X index=%u langid=0x%04X length=%u", at, type,
                   trace.value >> 8, trace.value & 0xFF, trace.index, trace.length);
        } else {
          ESP_LOGD(TAG, "CTRL @%lu SETUP bmRequestType=0x%02X bRequest=0x%02X wValue=0x%04X wIndex=0x%04X wLength=%u",
                   at, trace.request_type, trace.request, trace.value, trace.index, trace.length);
        }
        break;
      case usb::TraceKind::IRQ_REGISTERED: ESP_LOGD(TAG, "EP0 USB IRQ observer registered"); break;
      case usb::TraceKind::IRQ_REGISTER_FAILED: ESP_LOGW(TAG, "EP0 USB IRQ registration failed"); break;
      case usb::TraceKind::CLASS_RESET: ESP_LOGI(TAG, "BUS @%lu class reset callback", at); break;
      case usb::TraceKind::EP0_LIMIT: ESP_LOGD(TAG, "EP0 @%lu IRQ trace limit reached (32); bus/reset snapshots continue", at); break;
      case usb::TraceKind::EP0_IRQ:
      case usb::TraceKind::EP0_AFTER_RESET:
      case usb::TraceKind::EP0_POLL: {
        const auto &s = trace.ep0;
        const char *stage = trace.kind == usb::TraceKind::EP0_IRQ ? "irq-before" :
                            trace.kind == usb::TraceKind::EP0_AFTER_RESET ? "reset-after" : "poll";
        ESP_LOGD(TAG, "EP0 @%lu %s reset=%lu +%ums active=%08lX GINT=%08lX/%08lX DAINT=%08lX/%08lX",
                 at, stage, (unsigned long) s.reset_id, trace.value, (unsigned long) s.active,
                 (unsigned long) s.gintsts, (unsigned long) s.gintmsk, (unsigned long) s.daint, (unsigned long) s.daintmsk);
        if (s.active & (1U << 4)) {
          ESP_LOGD(TAG, "FIFO @%lu RXFLVL GRXSTSR=%08lX ep=%lu bytes=%lu pktsts=%lu (non-popping peek)", at,
                   (unsigned long) s.rx_status, (unsigned long) (s.rx_status & 15U),
                   (unsigned long) ((s.rx_status >> 4) & 0x7FFU), (unsigned long) ((s.rx_status >> 17) & 15U));
        }
        ESP_LOGD(TAG, "EP0 @%lu OUT ctl=%08lX int=%08lX size=%08lX dma=%08lX mask=%08lX",
                 at, (unsigned long) s.out_ctl, (unsigned long) s.out_int, (unsigned long) s.out_size,
                 (unsigned long) s.out_dma, (unsigned long) s.doepmsk);
        ESP_LOGD(TAG, "EP0 @%lu IN ctl=%08lX int=%08lX size=%08lX dma=%08lX mask=%08lX",
                 at, (unsigned long) s.in_ctl, (unsigned long) s.in_int, (unsigned long) s.in_size,
                 (unsigned long) s.in_dma, (unsigned long) s.diepmsk);
        ESP_LOGD(TAG, "EP0 @%lu core=%08lX hw=%08lX AHB=%08lX USB=%08lX DCFG=%08lX DCTL=%08lX DSTS=%08lX",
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

void log_capture_event(const usb::Event &event, uint32_t sequence) {
  char hex[129]{};
  for (size_t i = 0; i < event.size; i++) std::snprintf(hex + 2*i, 3, "%02X", event.data[i]);
  ESP_LOGD(TAG, "CAPTURE seq=%lu t_ms=%lu generation=%lu kind=%u length=%u hex=%s",
           (unsigned long)sequence, (unsigned long)event.at, (unsigned long)event.generation,
           unsigned(event.kind), unsigned(event.size), hex);
}
}  // namespace esphome::aldes_usb
