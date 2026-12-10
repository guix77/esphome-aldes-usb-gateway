// SPDX-License-Identifier: MIT
// Community mapping: Yann DOUBLET (2025), enriched by Neuvidor. See NOTICE.
#include "tflow_protocol.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace esphome::aldes_usb::tflow {
namespace {
uint16_t le16(const uint8_t *p) { return uint16_t(p[0]) | (uint16_t(p[1]) << 8); }
uint32_t le32(const uint8_t *p) { return uint32_t(le16(p)) | (uint32_t(le16(p + 2)) << 16); }
double temperature(uint8_t raw) { return raw == 0xFF ? NAN : raw * 0.5 - 20; }
}
namespace {
void command(uint8_t temperature, uint8_t mode, uint8_t parameter, uint8_t days, Command &out) {
  out = {0xFD, 0xA0, 0x09, 0xA0, temperature, mode, parameter, days, 0x9F, 0};
  uint8_t sum = 0;
  for (size_t i = 0; i < 9; i++) sum += out[i];
  out[9] = uint8_t(0U - sum);
}
}
bool encode_temperature(Model model, float temperature, Command &out) {
  if (model != Model::HYGRO_PLUS && model != Model::NANO) return false;
  const float minimum = model == Model::NANO ? 50 : 45;
  if (!std::isfinite(temperature) || temperature < minimum || temperature > 65 ||
      std::floor(temperature * 2) != temperature * 2) return false;
  command(uint8_t(temperature * 2), 0xFF, 0xFF, 0xFF, out);
  return true;
}
bool encode_mode(Mode mode, unsigned days, Command &out) {
  switch (mode) {
    case Mode::AUTO:
    case Mode::BOOST:
      command(0xFF, uint8_t(mode), 0xFF, 0xFF, out); return true;
    case Mode::COMFORT:
    case Mode::VACATION:
      if (days < 1 || days > 254) return false;
      command(0xFF, uint8_t(mode), 0, uint8_t(days), out); return true;
    default: return false;
  }
}
bool decode(const uint8_t *data, size_t size, Report &out) {
  if (data == nullptr || size != REPORT_SIZE || data[0] != 0x33 || data[1] != 0xFF ||
      data[2] != 0x4C || data[3] != 0x33 || data[75] != 0x32) return false;
  uint8_t sum = 0;
  for (size_t i = 0; i < size; i++) sum += data[i];
  if (sum != 0) return false;
  std::copy_n(data, size, out.bytes.begin());
  return true;
}
double Report::value(Field field) const {
  const auto *b = bytes.data();
  // Widen before addition; never add rounded display values or uint32 counters.
  const uint64_t vmc = le32(b + 41), hp = le32(b + 49), resistance = le32(b + 57);
  switch (field) {
    case Field::SETPOINT: return temperature(b[8]);
    case Field::HP_TEMPERATURE: return temperature(b[32]);
    case Field::VMC_TEMPERATURE: return temperature(b[33]);
    case Field::EVAPORATOR_TEMPERATURE: return temperature(b[34]);
    case Field::DHW_TOP_TEMPERATURE: return temperature(b[36]);
    case Field::DHW_BOTTOM_TEMPERATURE: return temperature(b[37]);
    case Field::HP_POWER: return b[30] * 2;
    case Field::STATE_RAW: return b[6];
    case Field::HEATING_MODE: return b[6] & 0x07;
    case Field::DHW_LEVEL: return b[9] & 0x03;
    case Field::COUNTER_1_RAW: return le16(b + 18);
    case Field::COUNTER_2_RAW: return le16(b + 23);
    case Field::OFF_PEAK_INPUT_RAW: return b[25];
    case Field::COMP_C: return b[28] / 2.0;
    case Field::COMP_R: return b[29] / 2.0;
    case Field::DP_RAW: return b[38];
    // Conservative exclusions pending hardware evidence. Zero RPM is valid.
    case Field::VENTILATION_FLOW: return b[39] == 0 || b[39] == 0xFF ? NAN : b[39] * 2 - 1;
    case Field::VENTILATION_SPEED: return b[40] == 0xFF ? NAN : b[40] * 10;
    case Field::VMC_ENERGY: return vmc / 60000.0;
    case Field::HP_ENERGY: return hp / 60000.0;
    case Field::RESISTANCE_ENERGY: return resistance / 60000.0;
    case Field::TOTAL_ENERGY: return (vmc + hp + resistance) / 60000.0;
    case Field::DHW_ENERGY: return (hp + resistance) / 60000.0;
    case Field::FILTER_WEAR: return b[65] <= 100 ? b[65] : NAN;
    case Field::HP_ACTIVE_RAW: return b[27];
    default: return NAN;
  }
}
bool Report::flag(Flag field, bool &value) const {
  switch (field) {
    case Flag::RESISTANCE_REQUEST: value = (bytes[6] & 0x40) != 0; return true;
    case Flag::HP_REQUEST: value = (bytes[6] & 0x30) != 0; return true;
    case Flag::RESISTANCE_ACTIVE: value = (bytes[9] & 0x08) != 0; return true;
    case Flag::HP_ACTIVE:
      if (bytes[27] != 0 && bytes[27] != 0xFF) return false;
      value = bytes[27] == 0; return true;
    default: return false;
  }
}
void Framer::reset() {
  if (size_) truncated++;
  size_ = 0;
}
void Framer::drop_() {
  if (size_ > 1) std::memmove(buffer_.data(), buffer_.data() + 1, size_ - 1);
  size_--;
}
void Framer::expire(uint32_t now) {
  if (size_ && now - last_byte_ > FRAGMENT_TIMEOUT_MS) reset();
}
void Framer::feed(const uint8_t *data, size_t size, uint32_t at) {
  expire(at);
  constexpr uint8_t header[] = {0x33, 0xFF, 0x4C, 0x33};
  for (size_t i = 0; i < size; i++) {
    buffer_[size_++] = data[i];
    last_byte_ = at;
    while (size_) {
      const auto prefix = std::min(size_, sizeof(header));
      if (!std::equal(buffer_.begin(), buffer_.begin() + prefix, header)) {
        if (size_ >= 3 && buffer_[0] == 0x33 && buffer_[1] == 0xFF) invalid++;
        drop_(); continue;
      }
      if (size_ < REPORT_SIZE) break;
      Report report;
      if (decode(buffer_.data(), size_, report)) {
        valid++; size_ = 0;
        if (callback_ != nullptr) callback_(context_, report, at);
      } else {
        invalid++; drop_();
      }
    }
  }
}
}  // namespace esphome::aldes_usb::tflow
