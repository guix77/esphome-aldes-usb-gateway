#pragma once
#include "tusb.h"
enum {DCD_EVENT_BUS_RESET=1,DCD_EVENT_UNPLUGGED=2,DCD_EVENT_SETUP_RECEIVED=6,DCD_EVENT_XFER_COMPLETE=7};
struct dcd_event_t {
 uint8_t rhport{0},event_id{0};
 struct {uint8_t speed{0};}bus_reset;
 tusb_control_request_t setup_received{};
};
inline unsigned fake_dcd_forwarded{0};
inline bool fake_dcd_last_isr{false};
inline const dcd_event_t *fake_dcd_last_pointer{nullptr};
extern "C" inline void __real_dcd_event_handler(const dcd_event_t *event,bool in_isr) {
 fake_dcd_forwarded++;fake_dcd_last_isr=in_isr;fake_dcd_last_pointer=event;
}
extern "C" void __wrap_dcd_event_handler(const dcd_event_t *event,bool in_isr);
