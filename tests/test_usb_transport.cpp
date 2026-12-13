// SPDX-License-Identifier: Apache-2.0
// Compiles the actual driver unchanged against a small, deterministic USB HAL.
#include "usb_transport.h"
#include "usb_descriptors.h"
#include "tinyusb.h"
#include "class/cdc/cdc.h"
#include "esp_timer.h"
#include "device/dcd.h"
#include "esp_intr_alloc.h"
#include "soc/periph_defs.h"
#include "soc/usb_dwc_struct.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include <algorithm>
#include <cassert>
#include <cstring>
#include <iostream>
namespace usb = esphome::aldes_usb::usb;
static const usbd_class_driver_t *driver;
static bool detailed=true;
static void open_interfaces() {
 assert(driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+9),58)==35);
 assert(driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+44),23)==23);
}
static void drain() {usb::Event e;while(usb::pop(e)){};}
static void deferred() {assert(fake_deferred);auto f=fake_deferred;fake_deferred=nullptr;f(nullptr);}
static usb::Event expect(usb::EventKind kind) {usb::Event e;assert(usb::pop(e));assert(e.kind==kind);return e;}
static void drain_traces(){usb::Trace trace;while(usb::pop_trace(trace)){};}
static void lifecycle(int id,bool remote_wakeup=false){
 tinyusb_event_t event{};event.id=id;event.suspended.remote_wakeup=remote_wakeup;
 assert(fake_config.event_cb);fake_config.event_cb(&event,fake_config.event_arg);
}
static void test_enumeration(){
 const auto before=usb::stats();const auto forwarded=fake_dcd_forwarded;
 dcd_event_t event{};event.event_id=DCD_EVENT_SETUP_RECEIVED;event.rhport=0;
 event.setup_received.bmRequestType=0x80;event.setup_received.bRequest=6;
 const uint16_t descriptors[]={0x0100,0x0200,0x0303};
 for(uint16_t descriptor:descriptors){
  event.setup_received.wValue=descriptor;event.setup_received.wIndex=0x0409;event.setup_received.wLength=255;
  const auto saved=event;__wrap_dcd_event_handler(&event,true);
  assert(fake_dcd_last_pointer==&event && fake_dcd_last_isr);
  assert(std::memcmp(&event,&saved,sizeof(event))==0);
  usb::Trace trace;assert(usb::pop_trace(trace)==detailed);
  if(detailed) {assert(trace.kind==usb::TraceKind::SETUP);
   assert(trace.value==descriptor && trace.index==0x0409 && trace.length==255 && trace.request_type==0x80);}
 }
 // SET_CONFIGURATION is recorded as its own request, never miscounted as a descriptor fetch.
 event.setup_received.bmRequestType=0;event.setup_received.bRequest=9;event.setup_received.wValue=1;
 __wrap_dcd_event_handler(&event,false);assert(!fake_dcd_last_isr);drain_traces();
 event.event_id=DCD_EVENT_BUS_RESET;event.bus_reset.speed=1;__wrap_dcd_event_handler(&event,true);
 usb::Trace trace;assert(usb::pop_trace(trace) && trace.kind==usb::TraceKind::BUS_RESET);
 assert(usb::stats().bus_resets==before.bus_resets+1);
 event.event_id=DCD_EVENT_UNPLUGGED;__wrap_dcd_event_handler(&event,true);
 assert(usb::pop_trace(trace) && trace.kind==usb::TraceKind::UNPLUGGED);
 event.event_id=DCD_EVENT_XFER_COMPLETE;__wrap_dcd_event_handler(&event,true);assert(!usb::pop_trace(trace));
 assert(fake_dcd_forwarded==forwarded+7);
 // CDC requests remain timestamped and ordered even without entity counters.
 for(uint8_t request:{uint8_t(0x21),uint8_t(0x20),uint8_t(0x22),uint8_t(0x23)}) {
  fake_time+=1000;event.event_id=DCD_EVENT_SETUP_RECEIVED;
  event.setup_received.bmRequestType=request==0x21?0xA1:0x21;
  event.setup_received.bRequest=request;event.setup_received.wValue=3;
  event.setup_received.wIndex=0;event.setup_received.wLength=request==0x20||request==0x21?7:0;
  __wrap_dcd_event_handler(&event,true);
  assert(usb::pop_trace(trace)==detailed);
  if(detailed) assert(trace.kind==usb::TraceKind::SETUP && trace.request==request &&
      trace.at==uint32_t(fake_time/1000) && trace.value==3 && trace.index==0 &&
      trace.length==event.setup_received.wLength && trace.request_type==event.setup_received.bmRequestType);
 }

 assert(fake_isr_sends>0 && fake_isr_critical_entries>0);
 for(int id:{TINYUSB_EVENT_ATTACHED,TINYUSB_EVENT_DETACHED,TINYUSB_EVENT_SUSPENDED,TINYUSB_EVENT_RESUMED})lifecycle(id,true);
 for(auto kind:{usb::TraceKind::MOUNT,usb::TraceKind::UNMOUNT,usb::TraceKind::SUSPEND,usb::TraceKind::RESUME}){
  assert(usb::pop_trace(trace) && trace.kind==kind);if(kind==usb::TraceKind::SUSPEND)assert(trace.value==1);
 }
 // A trace burst must never consume the packet queue or cause a protocol overflow.
 const auto overflows=usb::stats().overflows;const auto drops=usb::stats().trace_drops;
 event.event_id=DCD_EVENT_SETUP_RECEIVED;event.setup_received.bmRequestType=0x80;event.setup_received.bRequest=6;event.setup_received.wValue=0x0100;
 for(unsigned i=0;i<70;i++)__wrap_dcd_event_handler(&event,true);
 assert(usb::stats().trace_drops==drops+(detailed?6:0) && usb::stats().overflows==overflows && !usb::pending_events());
 drain_traces();
}
static unsigned irq_calls=0;
static bool irq_clear=false;
static void original_irq(void *arg) {
 assert(arg==reinterpret_cast<void *>(0x0100));irq_calls++;
 if(irq_clear){
  // Simulate TinyUSB clearing W1C bits and arming EP0 after reset.
  USB_DWC.gintsts_reg.val=0;USB_DWC.doepint0_reg.val=0;
  USB_DWC.doepctl0_reg.val=0x80008000;USB_DWC.doeptsiz0_reg.val=3U<<29;
  USB_DWC.doepdma0_reg.val=0x3FC90030;
 }
}
static void test_ep0(){
 const auto transfers=fake_transfers.size();
 intr_handle_t handle{};const auto arg=reinterpret_cast<void *>(0x0100);
 assert(__wrap_esp_intr_alloc(ETS_USB_INTR_SOURCE,ESP_INTR_FLAG_LOWMED,original_irq,arg,&handle)==ESP_OK);
 assert(fake_irq_handler!=original_irq && fake_irq_arg==arg && fake_irq_ret==&handle);
 assert(fake_irq_source==ETS_USB_INTR_SOURCE && fake_irq_flags==ESP_INTR_FLAG_LOWMED);
 const auto observed_handler=fake_irq_handler;
 usb::Trace t;assert(usb::pop_trace(t) && t.kind==usb::TraceKind::IRQ_REGISTERED);
 // Observe before W1C handling and after EP0 arming, invoke original exactly once.
 fake_time=1000000;USB_DWC.gintsts_reg.val=1U<<12;USB_DWC.gintmsk_reg.val=0xFFFFFFFF;
 USB_DWC.doepctl0_reg.val=0;USB_DWC.doepint0_reg.val=8;USB_DWC.doepdma0_reg.val=0;
 irq_clear=true;observed_handler(arg);irq_clear=false;assert(irq_calls==1);
 assert(usb::pop_trace(t) && t.kind==usb::TraceKind::EP0_IRQ && t.ep0.reset_id==1);
 assert(t.at==1000 && t.ep0.gintsts==(1U<<12) && t.ep0.out_ctl==0 && t.ep0.out_int==8);
 assert(usb::pop_trace(t) && t.kind==usb::TraceKind::EP0_AFTER_RESET);
 assert(t.ep0.out_ctl==0x80008000 && t.ep0.out_dma==0x3FC90030 && t.ep0.out_size==(3U<<29));
 // Three nonblocking snapshots, with actual elapsed time, no extra transfers or register writes.
 const auto saved=USB_DWC;
 fake_time=1009000;usb::service_diagnostics();assert(!usb::pop_trace(t));
 for(unsigned elapsed:{10,100,1000}){
  fake_time=(1000+elapsed)*1000;usb::service_diagnostics();
  assert(usb::pop_trace(t) && t.kind==usb::TraceKind::EP0_POLL && t.value==elapsed && t.ep0.reset_id==1);
 }
 usb::service_diagnostics();assert(!usb::pop_trace(t));assert(std::memcmp(&saved,&USB_DWC,sizeof(saved))==0);
 // RXFLVL peek observes status without popping or changing the FIFO, and forwards once.
 USB_DWC.gintsts_reg.val=1U<<4;USB_DWC.grxstsr_reg.val=(6U<<17)|(8U<<4);
 const auto fifo_before=USB_DWC;const auto fifo_calls=irq_calls;observed_handler(arg);
 assert(irq_calls==fifo_calls+1 && usb::pop_trace(t) && t.kind==usb::TraceKind::EP0_IRQ);
 assert(t.ep0.rx_status==((6U<<17)|(8U<<4)) && std::memcmp(&fifo_before,&USB_DWC,sizeof(fifo_before))==0);
 // Reset the IRQ trace budget before the bounded EP0 burst.
 USB_DWC.gintsts_reg.val=1U<<12;observed_handler(arg);drain_traces();
 // Ignore SOF and bulk EP1 interrupts; capture raw EP0 even before a DCD SETUP event.
 USB_DWC.gintsts_reg.val=1U<<3;observed_handler(arg);assert(!usb::pop_trace(t));
 USB_DWC.gintsts_reg.val=1U<<19;USB_DWC.daintmsk_reg.val=0xFFFFFFFF;
 USB_DWC.daint_reg.val=1U<<17;observed_handler(arg);assert(!usb::pop_trace(t));
 USB_DWC.daint_reg.val=1U<<16;USB_DWC.doepint0_reg.val=8;
 const auto regs=USB_DWC;
 for(unsigned i=0;i<32;i++){
  observed_handler(arg);assert(usb::pop_trace(t) && t.kind==usb::TraceKind::EP0_IRQ && t.ep0.out_int==8);
 }
 observed_handler(arg);assert(usb::pop_trace(t) && t.kind==usb::TraceKind::EP0_LIMIT);
 observed_handler(arg);assert(!usb::pop_trace(t));
 assert(std::memcmp(&regs,&USB_DWC,sizeof(regs))==0);
 // Bus reset bypasses the cap, rearms the observation budget, and handles time rollover.
 fake_time=int64_t(UINT32_MAX-4)*1000;USB_DWC.gintsts_reg.val=(1U<<12)|(1U<<13);
 observed_handler(arg);drain_traces();fake_time=5000;usb::service_diagnostics();
 assert(usb::pop_trace(t) && t.kind==usb::TraceKind::EP0_POLL && t.value==10 && t.ep0.reset_id==3);
 // Full trace queues do not suppress the real IRQ callback or contaminate protocol health.
 drain_traces();USB_DWC.gintsts_reg.val=1U<<11;
 const auto dropped=usb::stats().trace_drops,overflows=usb::stats().overflows,calls=irq_calls;
 for(unsigned i=0;i<70;i++)observed_handler(arg);
 assert(irq_calls==calls+70 && usb::stats().trace_drops==dropped+6 && usb::stats().overflows==overflows);
 drain_traces();
 // Unrelated sources, host/other ports, changed flags and IRAM handlers pass through verbatim.
 for(int flags:{ESP_INTR_FLAG_LOWMED|ESP_INTR_FLAG_IRAM,0}){
  __wrap_esp_intr_alloc(ETS_USB_INTR_SOURCE,flags,original_irq,arg,&handle);
  assert(fake_irq_handler==original_irq && fake_irq_flags==flags && fake_irq_arg==arg);
 }
 __wrap_esp_intr_alloc(43,ESP_INTR_FLAG_LOWMED,original_irq,arg,&handle);assert(fake_irq_handler==original_irq);
 __wrap_esp_intr_alloc(ETS_USB_INTR_SOURCE,ESP_INTR_FLAG_LOWMED,original_irq,nullptr,&handle);
 assert(fake_irq_handler==original_irq && fake_irq_arg==nullptr);
 fake_irq_result=-1;
 assert(__wrap_esp_intr_alloc(ETS_USB_INTR_SOURCE,ESP_INTR_FLAG_LOWMED,original_irq,arg,&handle)==-1);
 assert(usb::pop_trace(t) && t.kind==usb::TraceKind::IRQ_REGISTER_FAILED);fake_irq_result=ESP_OK;
 assert(fake_transfers.size()==transfers && !fake_deferred);
 USB_DWC.gintsts_reg.val=0;drain_traces();
}
static void test_no_ep0_observer(){
 intr_handle_t handle{};const auto arg=reinterpret_cast<void *>(0x0100);
 const auto calls=irq_calls, allocations=fake_irq_allocations;
 assert(__wrap_esp_intr_alloc(ETS_USB_INTR_SOURCE,ESP_INTR_FLAG_LOWMED,original_irq,arg,&handle)==ESP_OK);
 assert(fake_irq_handler==original_irq && fake_irq_arg==arg && fake_irq_ret==&handle);
 assert(fake_irq_source==ETS_USB_INTR_SOURCE && fake_irq_flags==ESP_INTR_FLAG_LOWMED && fake_irq_allocations==allocations+1);
 USB_DWC.gintsts_reg.val=(1U<<12)|(1U<<19);USB_DWC.gintmsk_reg.val=0xFFFFFFFF;
 const auto registers=USB_DWC;const auto transfers=fake_transfers.size();
 fake_irq_handler(arg);assert(irq_calls==calls+1 && std::memcmp(&registers,&USB_DWC,sizeof(registers))==0);
 for(unsigned elapsed:{10,100,1000}){fake_time=elapsed*1000;usb::service_diagnostics();}
 usb::Trace trace;assert(!usb::pop_trace(trace) && fake_transfers.size()==transfers && !fake_deferred);
 fake_irq_result=-1;
 assert(__wrap_esp_intr_alloc(ETS_USB_INTR_SOURCE,ESP_INTR_FLAG_LOWMED,original_irq,arg,&handle)==-1);
 assert(fake_irq_handler==original_irq);fake_irq_result=ESP_OK;
}
int main(int argc, char **) {
 detailed=argc==1;usb::set_detailed_tracing(detailed);
 uint8_t count;driver=usbd_app_driver_get_cb(&count);assert(count==1);
 assert(usb::start());assert(usb::start() && fake_installs==1);
 // Live configuration must not replace an already-installed IRQ handler.
 usb::set_detailed_tracing(!detailed);
 assert(std::memcmp(fake_config.descriptor.device,usb::DEVICE_DESCRIPTOR,18)==0);
 const uint8_t expected_device[]={
   0x12,0x01,0x00,0x02,0x02,0x02,0x00,0x40,0x3A,0x30,0x01,0x40,0x00,0x02,0x01,0x02,0x03,0x01};
 assert(std::memcmp(fake_config.descriptor.device,expected_device,sizeof(expected_device))==0);
 assert(fake_config.descriptor.string_count==4);
 assert(std::strcmp(fake_config.descriptor.string[1],"ESPHome")==0);
 assert(std::strcmp(fake_config.descriptor.string[2],"ESPHome")==0);
 assert(std::strcmp(fake_config.descriptor.string[3],"001122aabbcc")==0);
 const uint8_t expected_config[]={
   0x09,0x02,0x43,0x00,0x02,0x01,0x00,0xC0,0x32,
   0x09,0x04,0x00,0x00,0x01,0x02,0x02,0x01,0x00,
   0x05,0x24,0x00,0x10,0x01,0x05,0x24,0x01,0x00,0x01,
   0x04,0x24,0x02,0x02,0x05,0x24,0x06,0x00,0x01,
   0x07,0x05,0x82,0x03,0x08,0x00,0x10,
   0x09,0x04,0x01,0x00,0x02,0x0A,0x00,0x00,0x00,
   0x07,0x05,0x01,0x02,0x40,0x00,0x00,
   0x07,0x05,0x81,0x02,0x40,0x00,0x00};
 assert(std::memcmp(fake_config.descriptor.full_speed_config,expected_config,sizeof(expected_config))==0);
 const char *serial=fake_config.descriptor.string[3];
 assert(fake_config.descriptor.full_speed_config[7]==0xC0 && !fake_config.phy.self_powered);
 test_enumeration();if(detailed)test_ep0();else test_no_ep0_observer();
 open_interfaces();assert(fake_transfers.back().ep==1 && fake_transfers.back().size==64);
 auto *rx=fake_transfers.back().buffer;rx[0]=0xFA;rx[1]=0xFD;fake_time=1234000;
 const auto before=fake_transfers.size();driver->xfer_cb(0,1,XFER_RESULT_SUCCESS,64);
 assert(usb::pending_events());
 assert(fake_transfers.size()==before+1);rx[0]=0;const auto packet=expect(usb::EventKind::PACKET);
 assert(packet.data[0]==0xFA && packet.size==64 && packet.at==1234);
 assert(!usb::pending_events());
 driver->xfer_cb(0,1,XFER_RESULT_SUCCESS,0);assert(expect(usb::EventKind::PACKET).size==0);
 driver->xfer_cb(0,1,1,0);expect(usb::EventKind::RX_ERROR);
 fake_xfer=false;driver->xfer_cb(0,1,XFER_RESULT_SUCCESS,1);expect(usb::EventKind::PACKET);expect(usb::EventKind::RX_ERROR);fake_xfer=true;
 // Both interfaces share standard initial coding; SET becomes visible only after ACK.
 const uint8_t initial_coding[]={0x00,0xC2,0x01,0x00,0x00,0x00,0x08};
 tusb_control_request_t r{};r.bmRequestType=0xA1;r.bRequest=CDC_REQUEST_GET_LINE_CODING;r.wLength=7;
 assert(driver->control_xfer_cb(0,0,&r));assert(fake_control_size==7);
 assert(std::memcmp(fake_control_buffer,initial_coding,7)==0);
 const uint8_t codings[][7]={{0x80,0x25,0,0,0,0,8},{0x00,0xE1,0,0,2,1,7}};
 const uint8_t *previous=initial_coding;
 for(const auto &coding:codings) {
   r.bmRequestType=0x21;r.bRequest=CDC_REQUEST_SET_LINE_CODING;r.wIndex=1;
   assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&r));assert(fake_control_size==7);
   std::memcpy(fake_control_buffer,coding,7);
   assert(driver->control_xfer_cb(0,CONTROL_STAGE_DATA,&r));
   auto get=r;get.bmRequestType=0xA1;get.bRequest=CDC_REQUEST_GET_LINE_CODING;
   assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&get));
   assert(std::memcmp(fake_control_buffer,previous,7)==0);
   assert(driver->control_xfer_cb(0,CONTROL_STAGE_ACK,&r));
   assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&get));assert(fake_control_size==7);
   assert(std::memcmp(fake_control_buffer,coding,7)==0);previous=coding;
 }
 // A non-seven-byte SET must not replace the retained value at ACK.
 r.bmRequestType=0x21;r.bRequest=CDC_REQUEST_SET_LINE_CODING;r.wLength=6;
 assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&r));std::memset(fake_control_buffer,0xAB,7);
 assert(driver->control_xfer_cb(0,CONTROL_STAGE_DATA,&r));assert(driver->control_xfer_cb(0,CONTROL_STAGE_ACK,&r));
 r.bmRequestType=0xA1;r.bRequest=CDC_REQUEST_GET_LINE_CODING;r.wLength=7;
 assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&r));assert(std::memcmp(fake_control_buffer,previous,7)==0);
 for(uint8_t req:{CDC_REQUEST_SET_CONTROL_LINE_STATE,CDC_REQUEST_SEND_BREAK}){r.bRequest=req;assert(driver->control_xfer_cb(0,0,&r));assert(fake_control_size==0);}
 r.bRequest=0x99;assert(!driver->control_xfer_cb(0,0,&r));r.bmRequestType=0;assert(!driver->control_xfer_cb(0,0,&r));
 // Deferred submission, buffer lifetime, one transfer at a time, exact completion.
 uint8_t data[256];std::fill(data,data+256,0x5A);
 assert(!usb::submit(data,0) && !usb::submit(data,257));
 fake_mounted=false;assert(!usb::submit(data,8));fake_mounted=true;
 assert(usb::submit(data,8));data[0]=0;assert(!usb::submit(data,8));deferred();
 assert(fake_transfers.back().buffer[0]==0x5A && fake_transfers.back().size==8);
 driver->xfer_cb(0,0x81,0,8);expect(usb::EventKind::TX_DONE);
 assert(usb::submit(data,64));deferred();driver->xfer_cb(0,0x81,0,64);
 assert(fake_transfers.back().ep==0x81 && fake_transfers.back().size==0);
 assert(!usb::submit(data,8));driver->xfer_cb(0,0x81,0,0);expect(usb::EventKind::TX_DONE);
 assert(usb::submit(data,88));deferred();driver->xfer_cb(0,0x81,0,87);expect(usb::EventKind::TX_FAILED);
 fake_claim=false;assert(usb::submit(data,8));deferred();expect(usb::EventKind::TX_FAILED);fake_claim=true;
 fake_xfer=false;assert(usb::submit(data,8));deferred();expect(usb::EventKind::TX_FAILED);assert(fake_releases==1);fake_xfer=true;
 assert(usb::submit(data,8));fake_suspended=true;deferred();expect(usb::EventKind::TX_FAILED);
 assert(!usb::submit(data,8));fake_suspended=false;
 // Reset after submission but before the USB task sees it must discard that command.
 assert(usb::submit(data,8));const auto generation=usb::generation();driver->reset(0);
 assert(usb::generation()!=generation);expect(usb::EventKind::RESET);
 usb::Trace reset_trace;drain_traces();driver->reset(0);expect(usb::EventKind::RESET);
 assert(usb::pop_trace(reset_trace) && reset_trace.kind==usb::TraceKind::CLASS_RESET);
 const auto old=fake_transfers.size();deferred();expect(usb::EventKind::TX_FAILED);assert(fake_transfers.size()==old);
 open_interfaces();assert(usb::submit(data,8));deferred();
 driver->reset(0);expect(usb::EventKind::RESET);driver->xfer_cb(0,0x81,0,8);drain();
 // Queue pressure never blocks immediate OUT rearming and is counted.
 open_interfaces();for(unsigned i=0;i<40;i++)driver->xfer_cb(0,1,0,64);
 assert(usb::stats().overflows>=8);
 usb::Event queued, last;while(usb::pop(queued))last=queued;
 driver->xfer_cb(0,1,0,0);
 const auto after_loss=expect(usb::EventKind::PACKET);
 assert(after_loss.continuity==last.continuity+9U);
 // Full uninstall destroys pending deferred work and pending buffers; restart never resubmits.
 assert(usb::submit(data,8));assert(usb::stop() && fake_uninstalls==1);assert(!usb::running() && fake_deferred==nullptr);
 const auto stop_count=fake_transfers.size();assert(usb::start());assert(fake_transfers.size()==stop_count);
 assert(fake_config.descriptor.string[3]==serial && std::strcmp(serial,"001122aabbcc")==0);
 r.bmRequestType=0xA1;r.bRequest=CDC_REQUEST_GET_LINE_CODING;r.wLength=7;
 assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&r));assert(std::memcmp(fake_control_buffer,previous,7)==0);
 assert(!fake_deferred);fake_suspended=true;assert(!usb::mounted());fake_suspended=false;assert(usb::mounted());
 drain_traces();usb::service_diagnostics();usb::Trace stopped_trace;assert(!usb::pop_trace(stopped_trace));
 usb::stop();
 // Automatic restart must reject cached mount state until a new host attach.
 fake_mounted=true;assert(usb::start(true));assert(!usb::mounted());
 lifecycle(TINYUSB_EVENT_ATTACHED);assert(usb::mounted());assert(usb::stop());
 // Install and teardown failures still propagate to the automatic recovery owner.
 fake_install_result=-1;assert(!usb::start(true));fake_install_result=ESP_OK;
 assert(usb::start(true));fake_uninstall_result=-1;assert(!usb::stop());
 fake_uninstall_result=ESP_OK;
 std::cout<<"Detailed tracing="<<detailed<<"; PASS: actual USB driver, descriptors, ISR setup tracing/forwarding, read-only EP0 IRQ/reset/polls/limits/forwarding, lifecycle, isolated trace overflow, 115200/8N1 coding and SET retention only at ACK, transfers, no replay\n";
}
