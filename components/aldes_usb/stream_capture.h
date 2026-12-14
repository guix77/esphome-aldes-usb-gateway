// SPDX-License-Identifier: MIT
#pragma once
#include <cstddef>
#include <cstdint>
#include "esphome/core/log.h"
namespace esphome::aldes_usb {
inline void log_stream(const uint8_t *bytes, size_t size, uint32_t at, uint32_t &sequence, bool tx_request = false) {
  for (size_t offset = 0; offset < size; offset += 32) {
    const size_t n = size - offset < 32 ? size - offset : 32;
    char hex[65]{};
    static constexpr char digits[] = "0123456789ABCDEF";
    for (size_t i = 0; i < n; i++) {
      hex[2*i] = digits[bytes[offset+i] >> 4]; hex[2*i+1] = digits[bytes[offset+i] & 15];
    }
    if (tx_request) {
      ESP_LOGD("aldes_usb", "TX_REQUEST t_ms=%lu length=%u hex=%s; delivery unknown",
               (unsigned long) at, unsigned(n), hex);
    } else ESP_LOGD("aldes_usb", "STREAM seq=%lu t_ms=%lu length=%u hex=%s",
             (unsigned long) ++sequence, (unsigned long) at, unsigned(n), hex);
  }
}
}
