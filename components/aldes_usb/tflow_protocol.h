// SPDX-License-Identifier: MIT
// Community mapping: Yann DOUBLET (2025), enriched by Neuvidor. See NOTICE.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace esphome::aldes_usb::tflow {
constexpr size_t REPORT_SIZE = 77;
constexpr uint32_t FRAGMENT_TIMEOUT_MS = 1500;
constexpr uint32_t FRESH_MS = 60000;

enum class Model : uint8_t { HYGRO_PLUS, NANO };
enum class Mode : uint8_t { AUTO = 1, BOOST, COMFORT, VACATION };
using Command = std::array<uint8_t, 10>;
// TX temperatures have no RX -20 offset. Durations 00/FF remain reserved.
bool encode_temperature(Model model, float temperature, Command &out);
bool encode_mode(Mode mode, unsigned days, Command &out);

// Order also defines the ESPHome sensor registration indices.
enum class Field : uint8_t {
  SETPOINT, HP_TEMPERATURE, VMC_TEMPERATURE, EVAPORATOR_TEMPERATURE,
  DHW_TOP_TEMPERATURE, DHW_BOTTOM_TEMPERATURE, HP_POWER, STATE_RAW,
  HEATING_MODE, DHW_LEVEL, COUNTER_1_RAW, COUNTER_2_RAW, OFF_PEAK_INPUT_RAW,
  COMP_C, COMP_R, DP_RAW, VENTILATION_FLOW, VENTILATION_SPEED,
  VMC_ENERGY, HP_ENERGY, RESISTANCE_ENERGY, TOTAL_ENERGY, DHW_ENERGY,
  FILTER_WEAR, HP_ACTIVE_RAW, COUNT
};
enum class Flag : uint8_t { RESISTANCE_REQUEST, HP_REQUEST, RESISTANCE_ACTIVE, HP_ACTIVE, COUNT };

struct Report {
  std::array<uint8_t, REPORT_SIZE> bytes{};
  double value(Field field) const;
  // Unknown PAC codes are not interpreted as "off".
  bool flag(Flag field, bool &value) const;
};
bool decode(const uint8_t *data, size_t size, Report &out);

class Framer {
 public:
  using Callback = void (*)(void *, const Report &, uint32_t);
  void set_callback(Callback callback, void *context) { callback_ = callback; context_ = context; }
  void feed(const uint8_t *data, size_t size, uint32_t at);
  void expire(uint32_t now);
  void reset();
  bool partial() const { return size_ != 0; }
  uint32_t valid{0}, invalid{0}, truncated{0};
 protected:
  void drop_();
  std::array<uint8_t, REPORT_SIZE> buffer_{};
  size_t size_{0};
  uint32_t last_byte_{0};
  Callback callback_{nullptr};
  void *context_{nullptr};
};
}  // namespace esphome::aldes_usb::tflow
