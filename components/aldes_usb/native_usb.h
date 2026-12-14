// SPDX-License-Identifier: MIT
#pragma once

#include "esphome/core/defines.h"
#ifdef USE_ALDES_USB_NATIVE_CDC
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <utility>
#include "esphome/core/component.h"
#include "esphome/core/macros.h"
#include "esphome/core/version.h"
#include "esphome/core/log.h"
#include "esphome/components/tinyusb/tinyusb_component.h"

// esp_tinyusb 2.2.1 exports this default, immutable Full Speed descriptor.
// Do not edit the installed dependency or provide a descriptor callback override.
extern "C" const uint8_t descriptor_fs_cfg_default[];

namespace aldes_usb_config {
// Bind link polling to the actual consumer instance, independently of YAML IDs.
class LinkMonitor : public esphome::Component {
 public:
  LinkMonitor(esphome::tinyusb::TinyUSB *usb, std::function<void(bool)> update)
      : usb_(usb), update_(std::move(update)) {}
  void loop() override { update_(usb_->is_mounted() && !tud_suspended()); }
  // Refresh availability before the protocol consumers run at DATA priority.
  float get_setup_priority() const override { return esphome::setup_priority::DATA + 1.0f; }

 protected:
  esphome::tinyusb::TinyUSB *usb_;
  std::function<void(bool)> update_;
};

inline void configure(esphome::tinyusb::TinyUSB *usb) {
  static constexpr uint8_t expected[] = {
      0x09,0x02,0x4B,0x00,0x02,0x01,0x00,0xA0,0x32,
      0x08,0x0B,0x00,0x02,0x02,0x02,0x00,0x00,
      0x09,0x04,0x00,0x00,0x01,0x02,0x02,0x00,0x04,
      0x05,0x24,0x00,0x20,0x01,
      0x05,0x24,0x01,0x00,0x01,
      0x04,0x24,0x02,0x06,
      0x05,0x24,0x06,0x00,0x01,
      0x07,0x05,0x81,0x03,0x08,0x00,0x01,
      0x09,0x04,0x01,0x00,0x02,0x0A,0x00,0x00,0x00,
      0x07,0x05,0x02,0x02,0x40,0x00,0x00,
      0x07,0x05,0x82,0x02,0x40,0x00,0x00,
  };
  static constexpr size_t protocol_offset = 24;  // 9-byte config + 8-byte IAD + 7.
  static_assert(sizeof(expected) == 75 && expected[protocol_offset] == 0x00);
  static uint8_t configuration[sizeof(expected)];  // Valid for the driver's lifetime.

  // Fail before driver installation if the dependency no longer matches the baseline.
  if (descriptor_fs_cfg_default[2] != sizeof(expected) || descriptor_fs_cfg_default[3] != 0 ||
      std::memcmp(descriptor_fs_cfg_default, expected, sizeof(expected)) != 0) {
    ESP_LOGE("aldes_usb", "Native Configuration differs from the supported single-CDC configuration; stopping");
    std::abort();
  }
  std::memcpy(configuration, descriptor_fs_cfg_default, sizeof(configuration));
  configuration[protocol_offset] = 0x01;
  usb->set_full_speed_config(configuration);
}
}  // namespace aldes_usb_config

#endif  // USE_ALDES_USB_NATIVE_CDC
