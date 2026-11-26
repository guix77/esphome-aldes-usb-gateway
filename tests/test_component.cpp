// SPDX-License-Identifier: Apache-2.0
// Actual ESPHome adapter, state machine and USB driver with fake platform I/O.
#include "aldes_usb.h"
#include "usb_descriptors.h"
#include "tinyusb.h"
#include "nvs.h"
#include <algorithm>
#include <cassert>
#include <iostream>
using namespace esphome::aldes_usb;
using namespace esphome::aldes_usb::protocol;
static const usbd_class_driver_t *driver;
static void time_at(uint32_t ms){fake_time=int64_t(ms)*1000;}
static void open_interfaces(){
 driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+9),58);
 driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+44),23);
}
static Frame frame(uint8_t page=0x21,uint16_t value=2200){
 Frame f{};f.size=page==0x21?90:41;f.bytes[0]=page==0x21?0xFF:0xFA;f.bytes[1]=0xFD;
 f.bytes[2]=uint8_t(f.size);f.bytes[3]=0xFF;f.bytes[4]=page;f.bytes[f.size-2]=0xFE;
 if(page==0x21){f.bytes[13]=value&255;f.bytes[14]=value>>8;f.bytes[81]=1;f.bytes[82]=1;f.bytes[73]=75;}
 seal(f.bytes.data(),f.size);return f;
}
static void receive(AldesUSB &g,const Frame &f,uint32_t at){
 time_at(at);
 for(size_t off=0;off<f.size;off+=64){
  auto it=std::find_if(fake_transfers.rbegin(),fake_transfers.rend(),[](const FakeTransfer &t){return t.ep==1;});assert(it!=fake_transfers.rend());
  const auto n=std::min(size_t(64),size_t(f.size)-off);std::memcpy(it->buffer,f.bytes.data()+off,n);driver->xfer_cb(0,1,0,n);
 }
 g.loop();
}
static void stable(AldesUSB &g){receive(g,frame(),100);receive(g,frame(),20100);receive(g,frame(),40100);}
static void deferred(){assert(fake_deferred);auto f=fake_deferred;fake_deferred=nullptr;f(nullptr);}
static size_t in_count(){return std::count_if(fake_transfers.begin(),fake_transfers.end(),[](const FakeTransfer &t){return t.ep==0x81;});}
static void clean(){
 fake_install_result=fake_uninstall_result=ESP_OK;fake_uninstall_delay_ms=0;fake_mount_during_install=false;
 usb::stop();fake_transfers.clear();fake_deferred=nullptr;fake_mounted=true;fake_suspended=false;fake_nvs_durable.clear();fake_nvs_staged.clear();
 fake_nvs_open_ok=fake_nvs_commit_ok=true;fake_disconnect_ok=fake_connect_ok=true;time_at(0);
}
struct Fixture {
 AldesUSB gateway;ObservedSensor candidate;SetpointNumber number;ZoneClimate climate;
 esphome::text_sensor::TextSensor status,last_command;esphome::binary_sensor::BinarySensor available;
 Fixture(bool writes=false,bool recovery=false){
  gateway.enable_zone(0);gateway.set_zone_climate(0,&climate);climate.set_parent(&gateway,0);
  gateway.set_zone_number(0,&number);number.set_parent(&gateway,0);gateway.set_zone_report_temperature(0,&candidate);
  gateway.set_diagnostic_text(0,&status);gateway.set_diagnostic_text(2,&last_command);gateway.set_diagnostic_binary(1,&available);
  gateway.set_diagnostic_mode(!writes);gateway.set_allow_writes(writes);gateway.set_automatic_recovery(recovery);
  gateway.setup();assert(!gateway.failed);open_interfaces();
 }
 ~Fixture(){gateway.on_shutdown();}
};
static void mount_event(){
 tinyusb_event_t event{};event.id=TINYUSB_EVENT_ATTACHED;fake_config.event_cb(&event,nullptr);
}
static void test_full_reset(){
 clean();{
  Fixture f;stable(f.gateway);const auto transfers=in_count();const auto installs=fake_installs,uninstalls=fake_uninstalls;
  fake_uninstall_delay_ms=37;
  assert(f.gateway.request_usb_reset());assert(f.status.state=="usb_resetting");
  assert(!f.available.state && !f.number.has_state() && !f.climate.has_state());
  assert(fake_installs==installs && fake_uninstalls==uninstalls); // button only queues teardown
  assert(!f.gateway.request_usb_reset() && !f.gateway.request_usb_reconnect());
  time_at(40500);f.gateway.loop();assert(!usb::running() && fake_uninstalls==uninstalls+1);
  assert(fake_uninstall_done_at==40537 && fake_installs==installs);
  time_at(41536);f.gateway.loop();assert(fake_installs==installs);
  time_at(41537);f.gateway.loop();assert(usb::running() && fake_installs==installs+1);
  assert(fake_install_at-fake_uninstall_done_at==1000 && !fake_deferred && in_count()==transfers);
  assert(f.status.state=="usb_not_mounted" && fake_mounted && !usb::mounted()); // reject stale configured state
  assert(fake_config.descriptor.full_speed_config==usb::CONFIG_DESCRIPTOR);
  mount_event();open_interfaces();receive(f.gateway,frame(),41600);
  time_at(42600);f.gateway.loop(); // normal diagnostic publication interval
  assert(f.number.state==22 && f.status.state=="waiting_three_reports" && in_count()==transfers);
  fake_uninstall_delay_ms=0;
  // All three manual restarts consume the same persistent budget, with no replay.
  for(unsigned i=1;i<3;i++){
   assert(f.gateway.request_usb_reset());f.gateway.loop();
   time_at(uint32_t(fake_uninstall_done_at)+1000);f.gateway.loop();mount_event();
  }
  assert(!f.gateway.request_usb_reset() && fake_installs==installs+3 && in_count()==transfers);
 }
 // Budget survives a component/device restart; a soft reconnect cannot reset it.
 time_at(0);{
  Fixture f;assert(!f.gateway.request_usb_reset());
  assert(f.gateway.request_usb_reconnect());deferred();time_at(1000);f.gateway.loop();deferred();mount_event();
  assert(!f.gateway.request_usb_reset());
  time_at(3600000);f.gateway.loop();assert(f.gateway.request_usb_reset()); // original hourly release
 }
 clean();{
  Fixture f;time_at(UINT32_MAX-400);assert(f.gateway.request_usb_reset());f.gateway.loop();
  const auto installs=fake_installs;
  time_at(598);f.gateway.loop();assert(fake_installs==installs);
  time_at(599);f.gateway.loop();assert(fake_installs==installs+1);
 }
 clean();{
  Fixture f;assert(f.gateway.request_usb_reconnect());assert(!f.gateway.request_usb_reset());
 }
 clean();{
  Fixture f;assert(f.gateway.request_usb_reset());f.gateway.loop();const auto installs=fake_installs;
  f.gateway.on_shutdown();time_at(5000);f.gateway.loop();assert(fake_installs==installs);
 }
 clean();{
  Fixture f;fake_nvs_commit_ok=false;const auto uninstalls=fake_uninstalls;
  assert(!f.gateway.request_usb_reset());f.gateway.loop();
  assert(fake_uninstalls==uninstalls && f.status.state=="persistence_error_tx_disabled");
 }
 clean();{
  Fixture f;fake_uninstall_result=-1;assert(f.gateway.request_usb_reset());f.gateway.loop();
  assert(f.gateway.failed && f.status.state=="usb_reset_failed");const auto installs=fake_installs,uninstalls=fake_uninstalls;
  time_at(5000);f.gateway.loop();assert(fake_installs==installs && fake_uninstalls==uninstalls);
  assert(!f.gateway.request_usb_reset() && !f.gateway.request_usb_reconnect());
  fake_uninstall_result=ESP_OK;
 }
 clean();{
  Fixture f;assert(f.gateway.request_usb_reset());f.gateway.loop();fake_install_result=-1;
  time_at(1000);f.gateway.loop();assert(f.gateway.failed && f.status.state=="usb_reset_failed");
  const auto installs=fake_installs;time_at(90000);f.gateway.loop();assert(fake_installs==installs);
  fake_install_result=ESP_OK;
 }
 clean();{
  Fixture f;assert(f.gateway.request_usb_reset());f.gateway.loop();fake_mount_during_install=true;
  time_at(1000);f.gateway.loop();assert(usb::mounted()); // preserve a genuine early mount callback
 }
 clean();{
  Fixture f;uint8_t data[8]{};assert(usb::submit(data,8));
  assert(!f.gateway.request_usb_reset()); // transport owns TX even if Session has no transaction
 }
 clean();{
  fake_nvs_durable["budget"]={0xFF};Fixture f;assert(!f.gateway.request_usb_reset());
 }
 clean();
}
int main(){
 uint8_t n;driver=usbd_app_driver_get_cb(&n);
 test_full_reset();
 clean();{
  Fixture f;assert(!f.number.has_state() && !f.climate.has_state());stable(f.gateway);
  assert(f.number.state==22 && f.available.state && f.status.state=="ready_read_only");
  assert(!f.candidate.has_state() && std::isnan(f.climate.current_temperature));
  f.gateway.request_setpoint(0,24);assert(fake_deferred==nullptr && in_count()==0 && f.number.state==22);
  time_at(102000);f.gateway.loop();assert(!f.number.has_state() && !f.climate.has_state() && !f.available.state);
 }
 clean();{
  Fixture f;auto reading=frame();reading.bytes[53]=0x33;reading.bytes[54]=0x06;seal(reading.bytes.data(),reading.size);
  receive(f.gateway,reading,100);assert(f.candidate.has_state() && std::abs(f.candidate.state-15.87f)<0.01f);
  assert(std::abs(f.climate.current_temperature-15.87f)<0.01f);
  esphome::sensor::Sensor external;external.publish_state(21.5f);f.gateway.set_zone_temperature_sensor(0,&external);
  time_at(1200);f.gateway.loop();assert(f.climate.current_temperature==21.5f);
  assert(std::abs(f.candidate.state-15.87f)<0.01f);
  f.gateway.set_zone_temperature_sensor(0,nullptr);auto missing=frame();receive(f.gateway,missing,2200);
  assert(!f.candidate.has_state() && std::isnan(f.climate.current_temperature));
 }
 clean();{
  Fixture f;stable(f.gateway);const auto commits=fake_nvs_commits,connects=fake_connects,disconnects=fake_disconnects;
  const auto transfers=in_count();const auto installs=fake_installs,uninstalls=fake_uninstalls;
  assert(f.gateway.request_usb_reconnect());
  assert(!f.available.state && !f.number.has_state() && !f.climate.has_state());
  assert(f.status.state=="usb_reconnecting" && !f.gateway.request_usb_reconnect());
  assert(fake_disconnects==disconnects);time_at(40500);deferred();
  time_at(41499);f.gateway.loop();assert(!fake_deferred && fake_connects==connects);
  time_at(41500);f.gateway.loop();assert(fake_deferred);deferred();
  assert(fake_disconnects==disconnects+1 && fake_connects==connects+1);
  // A cached configured state must not turn this into a successful mount.
  assert(fake_mounted && !usb::mounted());time_at(42500);f.gateway.loop();assert(f.status.state=="usb_not_mounted");
  tinyusb_event_t mounted{};mounted.id=TINYUSB_EVENT_ATTACHED;fake_config.event_cb(&mounted,nullptr);
  receive(f.gateway,frame(),42600);assert(f.number.state==22);
  assert(in_count()==transfers && fake_installs==installs && fake_uninstalls==uninstalls && fake_nvs_commits==commits);
 }
 clean();{
  Fixture f(false,true);receive(f.gateway,frame(0x20),100);assert(fake_deferred);
  const auto before=fake_disconnects;
  assert(!f.gateway.request_usb_reconnect());assert(!f.gateway.request_usb_reset()); // pending recovery: do not cancel/replay
  deferred();driver->xfer_cb(0,0x81,0,8);time_at(110);f.gateway.loop();
  const auto budget=fake_nvs_durable.at("budget");
  assert(f.gateway.request_usb_reconnect());deferred();time_at(1110);f.gateway.loop();deferred();
  assert(fake_disconnects==before+1 && fake_nvs_durable.at("budget")==budget && in_count()==1);
 }
 clean();{
  Fixture f(true);stable(f.gateway);f.gateway.request_setpoint(0,24);assert(fake_deferred && in_count()==0);
  assert(!f.gateway.request_usb_reconnect());assert(!f.gateway.request_usb_reset());
  deferred();assert(fake_transfers.back().size==88 && fake_transfers.back().buffer[13]==0x60);
  assert(f.number.state==22);driver->xfer_cb(0,0x81,0,88);time_at(41200);f.gateway.loop();
  assert(f.last_command.state=="awaiting_readback");receive(f.gateway,frame(0x21,2400),60100);
  assert(f.number.state==24 && f.last_command.state=="confirmed_by_readback");
  f.gateway.request_setpoint(0,23);deferred();const auto before=in_count();const auto stopped=fake_uninstalls;
  fake_suspended=true;time_at(60200);f.gateway.loop();assert(fake_uninstalls==stopped+1 && !usb::running());
  assert(!f.number.has_state());fake_suspended=false;time_at(91200);f.gateway.loop();open_interfaces();
  assert(in_count()==before && fake_deferred==nullptr && f.last_command.state=="delivery_unknown_no_retry");
 }
 clean();{
  Fixture f(false,true);receive(f.gateway,frame(0x20),100);
  assert(fake_deferred && fake_nvs_durable.count("budget") && fake_nvs_commits>0);
  deferred();assert(fake_transfers.back().size==8 && fake_transfers.back().buffer[4]==0x40);
  driver->xfer_cb(0,0x81,0,8);time_at(200);f.gateway.loop();receive(f.gateway,frame(0x20),1000);
  assert(!fake_deferred && in_count()==1);
 }
 // Preserve NVS across a gateway restart; an unfinished recovery is not replayed or extended.
 fake_transfers.clear();time_at(0);{
  Fixture f(false,true);receive(f.gateway,frame(0x25),100);assert(!fake_deferred && in_count()==0);
  time_at(1100);f.gateway.loop();assert(f.status.state=="recovery_blocked");
 }
 clean();{
  Fixture f(false,true);fake_nvs_commit_ok=false;receive(f.gateway,frame(0x20),100);
  assert(!fake_deferred && in_count()==0);time_at(1100);f.gateway.loop();
  assert(f.status.state=="persistence_error_tx_disabled");
 }
 clean();{
  Fixture f(true);stable(f.gateway);f.gateway.request_setpoint(0,24);deferred();
  auto corrupt=frame();corrupt.bytes[30]^=1;receive(f.gateway,corrupt,40200);
  assert(!usb::running() && !f.number.has_state());
 }
 clean();{
  fake_nvs_durable["budget"]={0xFF,0xFF,0xFF};Fixture f(true,true);stable(f.gateway);
  assert(f.status.state=="persistence_error_tx_disabled");f.gateway.request_setpoint(0,24);assert(!fake_deferred);
 }
 clean();{
  Fixture f(true);uint32_t base=100;const auto installs=fake_installs;
  for(unsigned i=0;i<4;i++){
   receive(f.gateway,frame(),base);receive(f.gateway,frame(),base+20000);receive(f.gateway,frame(),base+40000);
   f.gateway.request_setpoint(0,24);deferred();const auto before=in_count();
   time_at(base+130000);f.gateway.loop();assert(!usb::running());assert(!f.gateway.request_usb_reconnect());assert(!f.gateway.request_usb_reset());
   time_at(base+160000);f.gateway.loop();assert(in_count()==before && !fake_deferred);
   if(i<3){assert(usb::running());open_interfaces();}else{assert(!usb::running() && f.status.state=="usb_restart_budget_exhausted");}
   base+=160100;
  }
  assert(fake_installs==installs+3);
 }
 clean();
 std::cout<<"PASS: actual component, full-stack reset/durable cap/failures/rollover/shutdown/fresh mount/no TX, diagnostic reconnect/invalidation/no TX/no NVS change, busy/restart refusal, passive boot, readback, suspend abort, durable recovery, corrupt/failed NVS, timeouts/budgets\n";
}
