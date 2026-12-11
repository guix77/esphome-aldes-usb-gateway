// SPDX-License-Identifier: MIT
#pragma once
#include "esphome/core/defines.h"
#ifdef USE_ALDES_USB_INSPIRAIR
#include "inspirair_protocol.h"
#include "usb_transport.h"
#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
namespace esphome::aldes_usb {
class InspirAIRSensor : public sensor::Sensor { public: void invalidate(); };
class InspirAIRTextSensor : public text_sensor::TextSensor { public: void invalidate(); };
class InspirAIRUSB : public Component {
 public:
  void set_slave_address(uint8_t slave) { slave_ = slave; }
  void set_sensor(uint8_t slot, InspirAIRSensor *s) { if (slot < sensors_.size()) sensors_[slot] = s; }
  void set_identity(uint8_t slot, InspirAIRTextSensor *s) { if (slot < 2) identities_[slot] = s; }
  void set_counter(uint8_t slot, sensor::Sensor *s) { if (slot < counters_.size()) counters_[slot] = s; }
  void set_status(text_sensor::TextSensor *s) { status_ = s; }
  void set_mounted(binary_sensor::BinarySensor *s) { mounted_ = s; }
  void set_available(binary_sensor::BinarySensor *s) { available_ = s; }
  void setup() override;
  void loop() override;
  void dump_config() override;
  void on_shutdown() override;
  float get_setup_priority() const override { return setup_priority::BUS; }
 protected:
  static void decoded_(void *context, const inspirair::Response &response, uint32_t at);
  void halt_();
  bool healthy_();
  void invalidate_(size_t slot);
  void diagnostics_();
  inspirair::Parser parser_;
  inspirair::Response staged_response_;
  std::array<InspirAIRSensor *, 8> sensors_{};
  std::array<InspirAIRTextSensor *, 2> identities_{};
  std::array<sensor::Sensor *, 9> counters_{};
  std::array<uint32_t, 8> received_{};
  std::array<bool, 8> seen_{}, rejected_{};
  text_sensor::TextSensor *status_{nullptr};
  binary_sensor::BinarySensor *mounted_{nullptr}, *available_{nullptr};
  usb::Stats health_{};
  uint32_t generation_{0}, continuity_{0}, sequence_{0}, submitted_{0}, delivered_at_{0}, next_at_{0}, staged_at_{0};
  uint32_t last_report_{0}, last_diag_{0};
  uint8_t slave_{2}, slot_{0};
  bool started_poll_{false}, pending_{false}, delivered_{false}, staged_{false}, halted_{false}, continuity_seen_{false}, report_seen_{false};
};
}  // namespace esphome::aldes_usb
#endif
