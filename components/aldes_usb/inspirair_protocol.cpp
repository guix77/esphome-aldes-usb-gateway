// SPDX-License-Identifier: MIT
#include "inspirair_protocol.h"
#include <algorithm>
namespace esphome::aldes_usb::inspirair {
uint16_t crc16(const uint8_t *data, size_t size) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < size; i++) {
    crc ^= data[i];
    for (unsigned bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ ((crc & 1) ? 0xA001 : 0);
  }
  return crc;
}
Request request(uint8_t slave, size_t slot) {
  if (slot >= REGISTERS.size() || slave < 1 || slave > 247) return {};
  const auto r = REGISTERS[slot];
  Request out{{slave, 3, uint8_t(r.address >> 8), uint8_t(r.address), 0, r.words, 0, 0}};
  const auto crc = crc16(out.data(), 6); out[6] = uint8_t(crc); out[7] = uint8_t(crc >> 8);
  return out;
}
bool allowed_request(const uint8_t *data, size_t size, uint8_t slave) {
  if (!data || size != 8 || slave < 1 || slave > 247) return false;
  for (size_t i = 0; i < REGISTERS.size(); i++) {
    const auto candidate = request(slave, i);
    if (std::equal(candidate.begin(), candidate.end(), data)) return true;
  }
  return false;
}
void Parser::feed(const uint8_t *data, size_t size, uint32_t at) {
  if (size_ && at - last_byte_ >= RESPONSE_MS) { reset(); truncated++; }
  for (size_t i = 0; i < size; i++) {
    last_byte_ = at; buffer_[size_++] = data[i];
    while (size_) {
      size_t length = 0;
      bool bad = buffer_[0] != slave_;
      if (!bad && size_ >= 2) bad = buffer_[1] != 3 && buffer_[1] != 0x83;
      if (!bad && size_ >= 3) {
        if (buffer_[1] == 0x83) length = 5;
        else if (buffer_[2] == 2 || buffer_[2] == 4) length = buffer_[2] + 5;
        else bad = true;
      }
      if (!bad && (!length || size_ < length)) break;
      if (!bad) {
        const auto crc = crc16(buffer_.data(), length - 2);
        bad = buffer_[length - 2] != uint8_t(crc) || buffer_[length - 1] != uint8_t(crc >> 8);
      }
      if (bad) {
        invalid++; std::move(buffer_.begin() + 1, buffer_.begin() + size_, buffer_.begin()); size_--; continue;
      }
      Response response;
      if (buffer_[1] == 0x83) response.exception = buffer_[2];
      else {
        response.words = buffer_[2] / 2;
        for (size_t j = 0; j < response.words; j++) response.data[j] = uint16_t(buffer_[3+j*2]) << 8 | buffer_[4+j*2];
      }
      reset(); valid++;
      if (callback_) callback_(context_, response, at);
    }
  }
}
}  // namespace esphome::aldes_usb::inspirair
