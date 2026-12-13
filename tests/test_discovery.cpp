// SPDX-License-Identifier: Apache-2.0
#include "discovery.h"
#include "usb_transport.h"
#include "usb_descriptors.h"
#include "tinyusb.h"
#include "class/cdc/cdc.h"
#include "nvs.h"
#include <algorithm>
#include <cassert>
#include <cstring>
#include <iostream>
using namespace esphome::aldes_usb;
static const usbd_class_driver_t *driver;
static void open_interfaces() {
 driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+9),58);
 driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+44),23);
}
static void packet(const uint8_t *data,size_t size) {
 auto it=std::find_if(fake_transfers.rbegin(),fake_transfers.rend(),[](const FakeTransfer &t){return t.ep==1;});
 assert(it!=fake_transfers.rend());if(size)std::memcpy(it->buffer,data,size);
 driver->xfer_cb(0,1,XFER_RESULT_SUCCESS,size);
}
static bool logged(const std::string &part) {
 return std::any_of(fake_logs.begin(),fake_logs.end(),[&](const std::string &line){return line.find(part)!=std::string::npos;});
}
static void no_tx() {
 const uint8_t command[]={0xFD,0xFA,8,0xFF,0x41,0x21,0xFE,0xA2};
 assert(!usb::submit(command,sizeof(command)) && !usb::submit(nullptr,0));
 assert(fake_deferred==nullptr);
 assert(std::none_of(fake_transfers.begin(),fake_transfers.end(),[](const FakeTransfer &t){return t.ep==0x81;}));
}
int main() {
 uint8_t count;driver=usbd_app_driver_get_cb(&count);assert(count==1);
 fake_mounted=true;fake_time=0;
 // A leftover/corrupt application journal cannot start restoration or disable capture.
 fake_nvs_durable["return"]={1,2,3};const auto nvs_before=fake_nvs_durable;
 esphome::text_sensor::TextSensor status;
 esphome::sensor::Sensor rx,drops;
 DiscoveryUSB d;d.set_status(&status);d.set_counter(0,&rx);d.set_counter(2,&drops);
 no_tx();d.setup();assert(!d.failed);open_interfaces();no_tx();
 const uint8_t arbitrary[]={0,0xFA,0xFD,0,0xFF,0x21,0xFE,0xFF};
 fake_time=1234000;packet(arbitrary,sizeof(arbitrary));
 uint8_t full[64];for(unsigned i=0;i<64;i++)full[i]=uint8_t(i);
 packet(full,64);packet(nullptr,0);
 // Keep an older-generation packet even when the USB reset arrives before draining.
 driver->reset(0);open_interfaces();d.loop();
 assert(logged("t_ms=1234") && logged("length=8 hex=00FAFD00FF21FEFF"));
 assert(logged("length=64 hex=00010203") && logged("3C3D3E3F"));
 assert(logged("length=0 hex="));no_tx();
 for(unsigned i=0;i<40;i++)packet(arbitrary,sizeof(arbitrary));
 d.loop();assert(logged("CAPTURE_LOSS") && status.state=="capture_loss");
 assert(drops.has_state() && drops.state>0);no_tx();
 // EP0 responses remain possible although application IN is forbidden.
 tusb_control_request_t request{};request.bmRequestType=0x21;
 request.bRequest=CDC_REQUEST_SET_CONTROL_LINE_STATE;
 assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&request));
 request.bmRequestType=0xA1;request.bRequest=CDC_REQUEST_GET_LINE_CODING;request.wLength=7;
 assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&request));
 const uint8_t initial_coding[]={0x00,0xC2,0x01,0x00,0x00,0x00,0x08};
 assert(fake_control_size==7 && std::memcmp(fake_control_buffer,initial_coding,7)==0);
 request.bmRequestType=0x21;request.bRequest=CDC_REQUEST_SET_LINE_CODING;
 assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&request));
 const uint8_t coding[]={0x80,0x25,0,0,0,0,8};std::memcpy(fake_control_buffer,coding,7);
 assert(driver->control_xfer_cb(0,CONTROL_STAGE_DATA,&request));
 auto get=request;get.bmRequestType=0xA1;get.bRequest=CDC_REQUEST_GET_LINE_CODING;
 assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&get));
 assert(std::memcmp(fake_control_buffer,initial_coding,7)==0);
 assert(driver->control_xfer_cb(0,CONTROL_STAGE_ACK,&request));
 assert(driver->control_xfer_cb(0,CONTROL_STAGE_SETUP,&get));assert(fake_control_size==7);
 assert(std::memcmp(fake_control_buffer,coding,7)==0);
 no_tx();assert(fake_nvs_durable==nvs_before);
 d.on_shutdown();no_tx();
 assert(usb::start());open_interfaces();no_tx();
 assert(usb::stop());
 std::cout<<"PASS: actual Discovery, arbitrary/64-byte/ZLP/old-generation capture, losses, NVS isolation, EP0, reset TX prohibition\n";
}
