// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "usb_transport.h"
namespace esphome::aldes_usb {
void log_usb_traces();
void log_capture_event(const usb::Event &event, uint32_t sequence);
}
