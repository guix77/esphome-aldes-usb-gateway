// SPDX-License-Identifier: MIT
// Include the implementation only in this test translation unit so the deferred
// private buffer can be fault-injected without production test hooks.
#include "usb_transport.cpp"
#include <cassert>
using namespace esphome::aldes_usb;
static void open_interfaces(const usbd_class_driver_t *driver) {
  assert(driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+9),58)==35);
  assert(driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+44),23)==23);
}
static void arm() { assert(fake_deferred);auto callback=fake_deferred;fake_deferred=nullptr;callback(nullptr); }
int main() {
  uint8_t count;const auto *driver=usbd_app_driver_get_cb(&count);assert(count==1);
  fake_mounted=true;fake_time=1000000;usb::set_inspirair_slave(17);assert(usb::start());open_interfaces(driver);
  // Slave configuration cannot be changed while the USB task owns TX state.
  usb::set_inspirair_slave(2);
  auto wrong=inspirair::request(2,0);assert(!usb::submit(wrong.data(),wrong.size()));
  const auto good=inspirair::request(17,0);
  for(unsigned fault=0;fault<4;fault++) {
    assert(usb::submit(good.data(),good.size(),3000));
    if(fault==0) usb::tx_buf[1]=6;
    if(fault==1) usb::tx_buf[3]=0x21;
    if(fault==2) usb::tx_buf[5]=2;
    if(fault<3) {
      auto crc=inspirair::crc16(usb::tx_buf,6);usb::tx_buf[6]=crc;usb::tx_buf[7]=crc>>8;
    } else usb::tx_buf[7]^=1;
    const auto transfers=fake_transfers.size();arm();
    assert(usb::idle() && fake_transfers.size()==transfers);
  }
  assert(usb::submit(good.data(),good.size(),3000));arm();
  assert(fake_transfers.back().ep==0x81 && fake_transfers.back().size==8);
  driver->xfer_cb(0,0x81,XFER_RESULT_SUCCESS,8);assert(usb::idle());assert(usb::stop());
}
