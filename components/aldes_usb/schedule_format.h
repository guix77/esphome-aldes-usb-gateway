// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
#include <string>

namespace esphome::aldes_usb {
// Low 24 bits represent hourly Comfort slots; high bits are not interpreted.
inline std::string format_schedule(const std::array<uint32_t, 7> &days, bool cooling) {
  constexpr uint32_t MASK = 0xFFFFFF;
  static const char *const names[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
  std::string out;
  for (size_t first = 0; first < 7;) {
    size_t last = first;
    const uint32_t mask = days[first] & MASK;
    while (last + 1 < 7 && (days[last + 1] & MASK) == mask) last++;
    if (!out.empty()) out += "; ";
    out += names[first];
    if (last != first) { out += "-"; out += names[last]; }
    out += " ";
    if (mask == 0) out += cooling ? "Off" : "Eco";
    else if (mask == MASK) out += "Comfort";
    else {
      bool separator = false;
      for (unsigned hour = 0; hour < 24;) {
        if (!(mask & (1UL << hour))) { hour++; continue; }
        const unsigned start = hour;
        while (hour < 24 && (mask & (1UL << hour))) hour++;
        char range[16]; std::snprintf(range, sizeof(range), "%02u:00-%02u:00", start, hour);
        if (separator) out += ", ";
        out += range; separator = true;
      }
    }
    first = last + 1;
  }
  if (out.size() <= 255) return out;
  // A complete, reversible 24-slot timeline always fits in one HA state.
  out = cooling ? "C=Comfort .=Off; " : "C=Comfort .=Eco; ";
  for (size_t day = 0; day < 7; day++) {
    if (day) out += "; ";
    out += names[day]; out += " ";
    for (unsigned hour = 0; hour < 24; hour++) out += (days[day] & (1UL << hour)) ? 'C' : '.';
  }
  return out;
}
}  // namespace esphome::aldes_usb
