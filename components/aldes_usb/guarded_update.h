// SPDX-License-Identifier: MIT
#pragma once
#ifdef USE_ALDES_USB_WEB_UPDATE
#include "aldes_usb.h"
#include "esphome/components/http_request/update/http_request_update.h"
namespace esphome::aldes_usb {
// Native HTTP transport, manifest handling and flash backend remain in ESPHome.
class GuardedUpdate : public update::UpdateEntity, public Component, public ota::OTAStateListener {
 public:
  void set_gateway(AldesUSB *v) { gateway_ = v; }
  void set_updater(http_request::HttpRequestUpdate *v) { updater_ = v; }
  void set_ota(http_request::OtaHttpRequestComponent *v) { ota_ = v; }
  float get_setup_priority() const override { return setup_priority::AFTER_WIFI - 1; }
  void setup() override {
    updater_->add_on_state_callback([this]() { mirror_(); });
    ota_->add_state_listener(this);
    mirror_();
  }
  void check() override { updater_->check(); }
  void perform(bool force) override {
    // Never force an unknown image/version: an available manifest is required.
    (void) force;
    if (updater_->state != update::UPDATE_STATE_AVAILABLE || !gateway_->begin_firmware_update()) return;
    updater_->perform(false);
  }
  void on_ota_state(ota::OTAState state, float, uint8_t) override {
    if (state == ota::OTA_ERROR || state == ota::OTA_ABORT) gateway_->end_firmware_update();
  }
 protected:
  void mirror_() { state_ = updater_->state; update_info_ = updater_->update_info; publish_state(); }
  AldesUSB *gateway_{};
  http_request::HttpRequestUpdate *updater_{};
  http_request::OtaHttpRequestComponent *ota_{};
};
}
#endif
