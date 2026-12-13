#pragma once
#include <cstddef>
#include <cstring>

namespace esphome {
inline constexpr size_t MAC_ADDRESS_BUFFER_SIZE = 13;
inline void get_mac_address_into_buffer(char (&buffer)[MAC_ADDRESS_BUFFER_SIZE]) {
  std::memcpy(buffer, "001122aabbcc", MAC_ADDRESS_BUFFER_SIZE);
}
}  // namespace esphome
