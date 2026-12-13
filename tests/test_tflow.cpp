// SPDX-License-Identifier: MIT
#include "tflow.h"
#include "usb_descriptors.h"
#include "fixtures/tflow_reports.h"
#include "tinyusb.h"
#include "class/cdc/cdc.h"
#include "device/dcd.h"
#include "freertos/queue.h"
#include "nvs.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
using namespace esphome::aldes_usb;
using namespace tflow_fixtures;
static const usbd_class_driver_t *driver;
static void open_interfaces() {
  assert(driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+9),58)==35);
  assert(driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+44),23)==23);
}
static void packet(const uint8_t *data,size_t size) {
  auto it=std::find_if(fake_transfers.rbegin(),fake_transfers.rend(),[](const FakeTransfer &t){return t.ep==1;});
  assert(it!=fake_transfers.rend());if(size)std::memcpy(it->buffer,data,size);
  driver->xfer_cb(0,1,XFER_RESULT_SUCCESS,size);
}
static bool logged(const std::string &text) {
  return std::any_of(fake_logs.begin(),fake_logs.end(),[&](const std::string &line){return line.find(text)!=std::string::npos;});
}
static void report(TFlowUSB &t) {
  packet(PYTHON_EXAMPLE.data(),64);t.loop();packet(nullptr,0);t.loop();
  packet(PYTHON_EXAMPLE.data()+64,13);t.loop();
}
static void no_tx() {
  const uint8_t command[]={0xFD,0xA0,9,0xA0,0xFF,1,0xFF,0xFF,0x9F,0x75};
  assert(!usb::submit(command,sizeof(command)) && fake_deferred==nullptr);
  assert(std::none_of(fake_transfers.begin(),fake_transfers.end(),[](const FakeTransfer &t){return t.ep==0x81;}));
}
int main() {
  uint8_t n;driver=usbd_app_driver_get_cb(&n);assert(n==1);fake_mounted=true;fake_time=1000000;
  fake_nvs_durable["return"]={1,2,3};const auto nvs_before=fake_nvs_durable;
  TFlowUSB t;esphome::sensor::Sensor top;esphome::text_sensor::TextSensor software;
  esphome::binary_sensor::BinarySensor active,available;esphome::text_sensor::TextSensor status,capture;
  esphome::sensor::Sensor errors;
  t.set_sensor(uint8_t(tflow::Field::DHW_TOP_TEMPERATURE),&top);t.set_software(&software);
  t.set_flag(uint8_t(tflow::Flag::HP_ACTIVE),&active);t.set_available(&available);
  t.set_status(&status);t.set_capture_status(&capture);t.set_counter(1,&errors);
  t.setup();assert(!t.failed);open_interfaces();assert(!top.has_state() && !available.state);no_tx();
  report(t);assert(top.has_state() && top.state==53.5f && available.state);
  assert(active.has_state() && !active.state && software.state=="26");no_tx();
  const auto flag_count=active.publications,software_count=software.publications;
  // Corrupt, unknown-format and incomplete reports never publish their values.
  const auto initial_publications=top.publications;
  auto corrupt=HACF_252;corrupt[76]^=1;
  packet(corrupt.data(),64);packet(corrupt.data()+64,13);t.loop();
  auto other=HACF_252;other[2]=0x4B;other[76]+=1;
  packet(other.data(),64);packet(other.data()+64,13);t.loop();
  packet(HACF_252.data(),30);t.loop();fake_time+=1501000;t.loop();
  packet(HACF_252.data()+30,47);t.loop();
  assert(top.state==53.5f && top.publications==initial_publications);
  // Diagnostic trace loss alone leaves report data fresh.
  dcd_event_t trace{};trace.event_id=DCD_EVENT_SETUP_RECEIVED;
  for(unsigned i=0;i<80;i++)__wrap_dcd_event_handler(&trace,false);
  t.loop();assert(top.has_state() && available.state && capture.state=="capture_loss");
  // A full queue followed by a final dropped packet: no successor arrives.
  // Include a complete OLD report in the backlog; it must not republish data.
  packet(PYTHON_EXAMPLE.data(),64);packet(PYTHON_EXAMPLE.data()+64,13);
  const auto before_loss_publications=top.publications;
  for(unsigned i=0;i<30;i++)packet(nullptr,0);
  packet(PYTHON_EXAMPLE.data(),64);assert(usb::stats().overflows>0);
  t.loop();assert(top.has_state() && top.state==53.5f && active.has_state() && !active.state && software.has_state() && software.state=="26" && !available.state);
  assert(top.publications==before_loss_publications && active.publications==flag_count && software.publications==software_count);
  assert(status.state=="rx_loss" && !usb::pending_events());
  t.loop();assert(top.has_state() && top.state==53.5f);report(t);assert(top.has_state());
  // Last RX_ERROR is itself dropped: counters detect it with no later event.
  for(unsigned i=0;i<32;i++)packet(nullptr,0);
  driver->xfer_cb(0,1,1,0);t.loop();assert(top.has_state() && top.state==53.5f && errors.state>0);
  report(t);assert(top.has_state());
  // Rearm failure with NO event enqueued at all (open path).
  fake_xfer=false;
  assert(driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+44),23)==0);
  fake_xfer=true;assert(!usb::pending_events());t.loop();assert(top.has_state() && top.state==53.5f && !available.state);
  open_interfaces();report(t);assert(top.has_state());
  // A loss happens while the loop logs an event: no publish from its fragments.
  packet(PYTHON_EXAMPLE.data(),64);
  fake_log_hook=[](){fake_xfer=false;driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+44),23);fake_xfer=true;};
  t.loop();packet(PYTHON_EXAMPLE.data()+64,13);t.loop();assert(top.has_state() && top.state==53.5f);
  report(t);assert(top.has_state());
  // Continuity gap is independently rejected even when counters are unchanged.
  packet(PYTHON_EXAMPLE.data(),64);t.loop();packet(PYTHON_EXAMPLE.data()+64,13);
  auto &raw=queue_storage[0]->values.front();usb::Event altered;std::memcpy(&altered,raw.data(),sizeof(altered));
  altered.continuity+=1;std::memcpy(raw.data(),&altered,sizeof(altered));
  t.loop();assert(top.has_state() && top.state==53.5f);report(t);assert(top.has_state());
  // Old-generation reports remain in raw capture but never reach entities.
  packet(HACF_252.data(),64);driver->reset(0);open_interfaces();
  packet(HACF_252.data()+64,13);t.loop();assert(top.has_state() && top.state==53.5f);
  assert(logged("hex=33FF4C3326") && logged("length=0 hex=") && logged("CAPTURE_LOSS"));
  report(t);assert(top.has_state());
  auto unknown=PYTHON_EXAMPLE;unknown[27]=0x42;unknown[36]=0xFF;unsigned sum=0;
  for(size_t i=0;i<76;i++)sum+=unknown[i];unknown[76]=uint8_t(0U-sum);
  packet(unknown.data(),64);packet(unknown.data()+64,13);t.loop();
  assert(top.has_state() && top.state==53.5f && active.has_state() && !active.state && available.state);
  report(t);assert(top.has_state());
  const auto held_publications=top.publications;
  fake_time+=60000000;t.loop();assert(top.has_state());
  fake_time+=1000;t.loop();assert(top.has_state() && top.state==53.5f && !available.state && status.state=="stale");
  assert(top.publications==held_publications);
  report(t);assert(top.has_state());fake_mounted=false;t.loop();assert(top.has_state() && top.state==53.5f);
  fake_mounted=true;report(t);assert(top.has_state());
  // Unchanged values still refresh the receive timestamp; unsigned rollover.
  fake_time=int64_t(UINT32_MAX-500)*1000;report(t);fake_time=1000000;t.loop();assert(top.has_state());
  tusb_control_request_t request{};request.bmRequestType=0x21;request.bRequest=CDC_REQUEST_SET_CONTROL_LINE_STATE;
  assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&request));
  request.bmRequestType=0xA1;request.bRequest=CDC_REQUEST_GET_LINE_CODING;request.wLength=7;
  assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&request));assert(fake_control_size==7);
  const uint8_t initial_coding[7]={0x00,0xC2,0x01,0x00,0x00,0x00,0x08};
  assert(std::memcmp(fake_control_buffer,initial_coding,7)==0);
  const uint8_t codings[][7]={{1,2,3,4,5,6,7},{8,9,10,11,12,13,14}};
  const uint8_t *previous=initial_coding;
  for(const auto &coding:codings) {
    request.bmRequestType=0x21;request.bRequest=CDC_REQUEST_SET_LINE_CODING;
    assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&request));assert(fake_control_size==7);
    std::memcpy(fake_control_buffer,coding,7);
    assert(driver->control_xfer_cb(0,CONTROL_STAGE_DATA,&request));
    // DATA must not publish the pending coding before ACK.
    auto get=request;get.bmRequestType=0xA1;get.bRequest=CDC_REQUEST_GET_LINE_CODING;
    assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&get));
    assert(std::memcmp(fake_control_buffer,previous,7)==0);
    assert(driver->control_xfer_cb(0,CONTROL_STAGE_ACK,&request));
    assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&get));assert(fake_control_size==7);
    assert(std::memcmp(fake_control_buffer,coding,7)==0);previous=coding;
    no_tx();
  }
  no_tx();assert(fake_nvs_durable==nvs_before);t.on_shutdown();assert(top.has_state() && top.state==53.5f);no_tx();
  assert(usb::start());open_interfaces();no_tx();assert(usb::stop());
  // Receive callbacks can run before driver installation returns. Do not absorb
  // that loss into the initial counter baseline and accept its queued report.
  TFlowUSB early;esphome::sensor::Sensor early_top;
  early.set_sensor(uint8_t(tflow::Field::DHW_TOP_TEMPERATURE),&early_top);
  fake_install_hook=[](){
    open_interfaces();packet(PYTHON_EXAMPLE.data(),64);packet(PYTHON_EXAMPLE.data()+64,13);
    for(unsigned i=0;i<38;i++)packet(nullptr,0);
  };
  early.setup();early.loop();assert(!early_top.has_state());
  report(early);assert(early_top.has_state());no_tx();early.on_shutdown();
  std::cout<<"PASS T.Flow adapter: counter-only/final RX losses, backlog quarantine, continuity, generation, raw capture, unknowns, freshness, EP0, no TX/NVS\n";
}
