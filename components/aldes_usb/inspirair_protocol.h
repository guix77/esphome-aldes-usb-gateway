// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace esphome::aldes_usb::inspirair {
struct Register { uint16_t address; uint8_t words; };
// Poll order is also the entity slot order. Probe operating level first.
constexpr std::array<Register, 8> REGISTERS{{{0x0420,1},{0x0001,2},{0x0008,2},{0x000C,1},
                                         {0x015E,1},{0x015F,1},{0x015C,1},{0x0180,1}}};
constexpr uint32_t POLL_MS = 5000, DELIVERY_MS = 3000, RESPONSE_MS = 3000, FRESH_MS = 120000;
using Request = std::array<uint8_t, 8>;
uint16_t crc16(const uint8_t *data, size_t size);
bool allowed_request(const uint8_t *data, size_t size, uint8_t slave);
Request request(uint8_t slave, size_t slot);
struct Response { uint8_t exception{0}, words{0}; std::array<uint16_t, 2> data{}; };
class Parser {
 public:
  using Callback = void (*)(void *, const Response &, uint32_t);
  void configure(uint8_t slave, Callback callback, void *context) { slave_ = slave; callback_ = callback; context_ = context; }
  void reset() { size_ = 0; }
  void feed(const uint8_t *data, size_t size, uint32_t at);
  uint32_t valid{0}, invalid{0}, truncated{0};
 protected:
  std::array<uint8_t, 9> buffer_{};
  size_t size_{0};
  uint32_t last_byte_{0};
  uint8_t slave_{2};
  Callback callback_{nullptr};
  void *context_{nullptr};
};
}  // namespace esphome::aldes_usb::inspirair
