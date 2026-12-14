// SPDX-License-Identifier: MIT
#include "discovery.h"
#include "fake_uart.h"
#include "nvs.h"
#include <cassert>
int main() {
  FakeUART port;esphome::aldes_usb::DiscoveryUSB d;d.set_uart_parent(&port);
  esphome::sensor::Sensor count;d.set_counter(0,&count);d.setup();
  const auto storage=fake_nvs_durable;
  uint8_t bytes[255];for(size_t i=0;i<sizeof(bytes);i++)bytes[i]=i;
  port.receive(bytes,sizeof(bytes));fake_time=1234000;d.loop();
  assert(port.available()==0 && port.writes.empty() && count.state==255);
  std::string capture;for(auto &s:fake_logs)capture+=s+'\n';
  assert(capture.find("STREAM seq=1 t_ms=1234 length=32 hex=00010203")!=std::string::npos);
  assert(capture.find("generation=")==std::string::npos && capture.find("EP0")==std::string::npos);
  assert(fake_nvs_durable==storage);d.on_shutdown();port.receive(bytes,1);d.loop();assert(port.available()==1 && port.writes.empty());
}
