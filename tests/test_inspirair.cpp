// SPDX-License-Identifier: MIT
#include "inspirair.h"
#include "usb_descriptors.h"
#include "tinyusb.h"
#include "class/cdc/cdc.h"
#include "freertos/queue.h"
#include "nvs.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>
using namespace esphome::aldes_usb;
static const usbd_class_driver_t *driver;
static void open_interfaces() {
  assert(driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+9),58)==35);
  assert(driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+44),23)==23);
}
static void arm() { assert(fake_deferred);auto callback=fake_deferred;fake_deferred=nullptr;callback(nullptr); }
static void packet(const uint8_t *bytes,size_t size) {
  auto it=std::find_if(fake_transfers.rbegin(),fake_transfers.rend(),[](const FakeTransfer &t){return t.ep==1;});
  assert(it!=fake_transfers.rend());if(size)std::memcpy(it->buffer,bytes,size);
  driver->xfer_cb(0,1,XFER_RESULT_SUCCESS,size);
}
static void respond(InspirAIRUSB &t, uint16_t a, uint16_t b=0x1234, bool exception=false) {
  const auto &tx=fake_transfers.back();assert(tx.ep==0x81 && tx.size==8);
  unsigned words=tx.buffer[5];
  driver->xfer_cb(0,0x81,XFER_RESULT_SUCCESS,8);t.loop();
  std::vector<uint8_t> r{2,uint8_t(exception?0x83:3),uint8_t(exception?a:words*2)};
  if(!exception) { r.push_back(a>>8);r.push_back(a);if(words==2){r.push_back(b>>8);r.push_back(b);} }
  auto crc=inspirair::crc16(r.data(),r.size());r.push_back(crc);r.push_back(crc>>8);
  packet(r.data(),2);t.loop();packet(r.data()+2,r.size()-2);t.loop();
}
int main(int argc,char **argv) {
  std::string scenario=argc>1?argv[1]:"normal";
  uint8_t n;driver=usbd_app_driver_get_cb(&n);assert(n==1);fake_mounted=true;fake_time=1000000;
  auto nvs=fake_nvs_durable;
  InspirAIRUSB t;esphome::sensor::Sensor level,temp,software;esphome::text_sensor::TextSensor identity;
  esphome::text_sensor::TextSensor status;esphome::binary_sensor::BinarySensor available;
  t.set_sensor(0,&level);t.set_sensor(4,&temp);t.set_sensor(3,&software);t.set_identity(0,&identity);t.set_status(&status);t.set_available(&available);
  t.setup();open_interfaces();t.loop();assert(!fake_deferred);
  // CDC setup is shared with the other profiles and never authorizes application TX.
  tusb_control_request_t coding_request{};coding_request.bmRequestType=0xA1;
  coding_request.bRequest=CDC_REQUEST_GET_LINE_CODING;coding_request.wLength=7;
  const uint8_t initial_coding[]={0x00,0xC2,0x01,0x00,0x00,0x00,0x08};
  assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&coding_request));
  assert(fake_control_size==7 && std::memcmp(fake_control_buffer,initial_coding,7)==0);
  coding_request.bmRequestType=0x21;coding_request.bRequest=CDC_REQUEST_SET_LINE_CODING;
  assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&coding_request));
  const uint8_t coding[]={0x80,0x25,0,0,0,0,8};std::memcpy(fake_control_buffer,coding,7);
  assert(driver->control_xfer_cb(0,CONTROL_STAGE_DATA,&coding_request));
  auto get_coding=coding_request;get_coding.bmRequestType=0xA1;get_coding.bRequest=CDC_REQUEST_GET_LINE_CODING;
  assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&get_coding));assert(std::memcmp(fake_control_buffer,initial_coding,7)==0);
  assert(driver->control_xfer_cb(0,CONTROL_STAGE_ACK,&coding_request));
  assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&get_coding));
  assert(fake_control_size==7 && std::memcmp(fake_control_buffer,coding,7)==0 && !fake_deferred);
  driver->reset(0);open_interfaces();t.loop();assert(usb::running());
  packet(nullptr,0);t.loop();
  auto request=inspirair::request(2,0);
#if defined(USE_ALDES_USB_DISCOVERY) || defined(USE_ALDES_USB_APPLICATION_TX) || defined(USE_ALDES_USB_TFLOW) || !defined(USE_ALDES_USB_INSPIRAIR_TX)
  assert(!usb::submit(request.data(),request.size()));t.on_shutdown();return 0;
#endif
  auto bad=request;bad[1]=6;auto crc=inspirair::crc16(bad.data(),6);bad[6]=crc;bad[7]=crc>>8;
  assert(!usb::submit(bad.data(),8));
  bad=request;bad[3]=0x21;crc=inspirair::crc16(bad.data(),6);bad[6]=crc;bad[7]=crc>>8;
  assert(!usb::submit(bad.data(),8));
  auto other=inspirair::request(3,0);assert(!usb::submit(other.data(),8));
  fake_time+=5000000;t.loop();assert(fake_deferred);
  assert(!usb::submit(request.data(),8));
  if(scenario=="deferred_health") {
    for(int i=0;i<40;i++)packet(nullptr,0);
    arm();assert(usb::idle());t.loop();assert(status.state=="halted_restart_required");return 0;
  }
  if(scenario=="delivery_timeout") {
    fake_time+=3000000;arm();assert(usb::idle());t.loop();assert(status.state=="halted_restart_required");return 0;
  }
  arm();assert(std::equal(request.begin(),request.end(),fake_transfers.back().buffer));
  if(scenario=="armed_timeout") {
    fake_time+=3000000;t.loop();assert(!usb::running() && !level.has_state());return 0;
  }
  if(scenario=="response_timeout") {
    driver->xfer_cb(0,0x81,XFER_RESULT_SUCCESS,8);t.loop();
    fake_time+=3000000;
    const uint8_t late[]={2,3,2,0,1,0x3D,0x84};packet(late,7);t.loop();
    assert(status.state=="halted_restart_required" && !level.has_state());
    fake_time+=900000000;t.loop();assert(!fake_deferred && !usb::running());return 0;
  }
  if(scenario=="validation") {
    const uint8_t good[]={2,3,2,0,1,0x3D,0x84};
    packet(good,7);t.loop();assert(!level.has_state()); // Before delivery.
    driver->xfer_cb(0,0x81,XFER_RESULT_SUCCESS,8);t.loop();
    for (unsigned fault=0;fault<4;fault++) {
      std::vector<uint8_t> r{2,3,2,0,1};
      if(fault==0)r[0]=3;
      if(fault==1)r[1]=4;
      if(fault==2){r[2]=4;r.push_back(0);r.push_back(1);}
      auto crc=inspirair::crc16(r.data(),r.size());r.push_back(crc);r.push_back(crc>>8);
      if(fault==3)r.back()^=1;
      packet(r.data(),r.size());t.loop();assert(!level.has_state());
    }
    std::vector<uint8_t> concatenated(good,good+7);concatenated.insert(concatenated.end(),good,good+7);
    packet(concatenated.data(),concatenated.size());t.loop();
    assert(level.has_state() && level.state==1 && level.publications==1 && !fake_deferred);
    t.on_shutdown();return 0;
  }
  if(scenario=="rx_error") {
    driver->xfer_cb(0,1,1,0);t.loop();assert(!usb::running() && !level.has_state());return 0;
  }
  if(scenario=="generation") {
    driver->reset(0);open_interfaces();t.loop();assert(status.state=="halted_restart_required");return 0;
  }
  if(scenario=="gap") {
    driver->xfer_cb(0,0x81,XFER_RESULT_SUCCESS,8);
    auto &raw=queue_storage[0]->values.front();usb::Event e;std::memcpy(&e,raw.data(),sizeof(e));
    e.continuity+=2;std::memcpy(raw.data(),&e,sizeof(e));t.loop();
    assert(status.state=="halted_restart_required");return 0;
  }
  respond(t,1);assert(level.has_state() && level.state==1);
  if(scenario=="disconnect") {
    fake_mounted=false;t.loop();assert(level.has_state() && level.state==1 && !available.state && !usb::running());return 0;
  }
  // No second request until the conservative interval expires.
  t.loop();assert(!fake_deferred);
  for(size_t slot=1;slot<8;slot++) {
    fake_time+=5000000;t.loop();arm();auto expected=inspirair::request(2,slot);
    assert(std::equal(expected.begin(),expected.end(),fake_transfers.back().buffer));
    respond(t,slot==4?0xFF9C:slot==3?0xFFFF:2,0x1234,slot==6);
  }
  assert(identity.state=="0002 1234" && software.state==65535 && temp.state==-1.0f);
  // Rejected bypass is skipped on subsequent rounds, with other slots retained.
  for(size_t slot: {0,1,2,3,4,5,7}) {
    fake_time+=5000000;t.loop();arm();auto expected=inspirair::request(2,slot);
    assert(std::equal(expected.begin(),expected.end(),fake_transfers.back().buffer));respond(t,2);
  }
  // Delayed loop expires internal freshness without clearing numeric states.
  const auto level_count=level.publications,temp_count=temp.publications,identity_count=identity.publications;
  fake_time+=120001000;t.loop();
  assert(level.has_state() && level.state==2 && temp.has_state() && temp.state==0.02f && identity.has_state() && identity.state=="0002 1234");
  assert(!available.state && level.publications==level_count && temp.publications==temp_count && identity.publications==identity_count);
  assert(nvs==fake_nvs_durable);t.on_shutdown();
  assert(identity.has_state() && identity.state=="0002 1234" && !available.state);
}
