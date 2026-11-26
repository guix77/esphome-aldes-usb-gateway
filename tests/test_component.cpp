// SPDX-License-Identifier: Apache-2.0
// Actual ESPHome adapter, state machine and USB driver with fake platform I/O.
#include "aldes_usb.h"
#include "fixtures/write_readbacks.h"
#include "fixtures/secondary_captures.h"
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
 AldesUSB gateway;ObservedSensor candidate;ZoneClimate climate;
 esphome::text_sensor::TextSensor status,last_command;esphome::binary_sensor::BinarySensor available;
 Fixture(bool writes=false,bool recovery=false){
  gateway.enable_zone(0);gateway.set_zone_climate(0,&climate);climate.set_parent(&gateway,0);
  gateway.set_zone_report_temperature(0,&candidate);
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
  assert(!f.available.state && std::isnan(f.climate.target_temperature) && !f.climate.has_state());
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
  assert(f.climate.target_temperature==22 && f.status.state=="waiting_three_reports" && in_count()==transfers);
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
static std::string rejected_reason;
static std::vector<uint8_t> rejected_bytes;
static void rejection(void *,const uint8_t *p,size_t n,const char *reason){rejected_reason=reason;rejected_bytes.assign(p,p+n);}
static void test_rejections(){
 Framer parser;parser.set_rejected_callback(rejection);
 auto packet=frame();packet.bytes[30]^=1;
 parser.feed_packet(packet.bytes.data(),64,0);parser.feed_packet(packet.bytes.data()+64,26,1);
 assert(rejected_reason=="checksum mismatch" && rejected_bytes.size()==90 && rejected_bytes[30]==packet.bytes[30]);
 parser.feed_packet(packet.bytes.data(),10,2);assert(rejected_reason=="incomplete frame at USB transfer boundary");
 parser.feed_packet(packet.bytes.data(),64,3);parser.expire(1504);assert(rejected_reason=="incomplete frame timeout");
}
static uint32_t fat(unsigned y,unsigned m,unsigned d,unsigned h,unsigned min,unsigned sec){return ((y-1980)<<25)|(m<<21)|(d<<16)|(h<<11)|(min<<5)|(sec/2);}
static void test_report21_entities(){
 clean();{
  Fixture f;ObservedTextSensor clock,departure,return_date;ObservedSensor level;ModeSelect ecs;esphome::time::RealTimeClock source;
  ecs.options={"Off","On","Boost"};f.gateway.set_ecs_mode(&ecs);f.gateway.set_ecs_level(&level);
  f.gateway.set_vacation_departure(&departure);f.gateway.set_vacation_return(&return_date);f.gateway.set_time_source(&source);f.gateway.set_pac_clock(&clock);
  auto report=frame();auto stamp=fat(2026,11,26,12,34,56);
  for(unsigned i=0;i<4;i++)report.bytes[77+i]=stamp>>(8*i);
  auto depart=fat(2026,7,10,12,0,0),ret=fat(2026,11,26,12,0,0);
  for(unsigned i=0;i<4;i++){report.bytes[5+i]=depart>>(8*i);report.bytes[9+i]=ret>>(8*i);}
  report.bytes[82]=2;report.bytes[73]=24;seal(report.bytes.data(),report.size);
  setenv("TZ","UTC0",1);tzset();receive(f.gateway,report,100);
  assert(departure.state=="2026-07-10T12:00:00Z" && return_date.state=="2026-11-26T12:00:00Z");
  assert(clock.state=="2026-11-26T12:34:56Z" && level.state==24 && ecs.has_state());
  const auto clock_count=clock.publications,climate_count=f.climate.publications,departure_count=departure.publications;
  receive(f.gateway,report,1100);assert(clock.publications==clock_count && f.climate.publications==climate_count && departure.publications==departure_count);
  setenv("TZ","CET-1CEST,M3.5.0,M10.5.0/3",1);tzset();receive(f.gateway,report,2200);
  assert(clock.state=="2026-11-26T11:34:56Z");
  assert(departure.state=="2026-07-10T10:00:00Z" && return_date.state=="2026-11-26T11:00:00Z");
  stamp=fat(2026,7,1,12,0,0);for(unsigned i=0;i<4;i++)report.bytes[77+i]=stamp>>(8*i);
  seal(report.bytes.data(),report.size);receive(f.gateway,report,3300);assert(clock.state=="2026-07-01T10:00:00Z");
  stamp=fat(2026,3,29,2,30,0);for(unsigned i=0;i<4;i++)report.bytes[77+i]=stamp>>(8*i);
  seal(report.bytes.data(),report.size);receive(f.gateway,report,4400);assert(!clock.has_state());
  const auto invalid_date=fat(2025,2,29,12,0,0);for(unsigned i=0;i<4;i++)report.bytes[5+i]=invalid_date>>(8*i);
  report.bytes[82]=3;report.bytes[73]=101;for(unsigned i=77;i<81;i++)report.bytes[i]=0;
  seal(report.bytes.data(),report.size);receive(f.gateway,report,5500);
  assert(!clock.has_state() && !ecs.has_state() && !level.has_state() && !departure.has_state() && return_date.has_state() && f.available.state);
  for(unsigned i=5;i<13;i++)report.bytes[i]=0;seal(report.bytes.data(),report.size);
  receive(f.gateway,report,6600);assert(!departure.has_state() && !return_date.has_state());
  time_at(67000);f.gateway.loop();assert(!clock.has_state() && !departure.has_state() && !return_date.has_state() && !f.available.state);
  setenv("TZ","UTC0",1);tzset();
 }
 clean();
}
static void test_no_fan_modes(){
 struct ExposedClimate : ZoneClimate {using ZoneClimate::traits;};
 ExposedClimate climate;assert(!climate.traits().get_supports_fan_modes() && !climate.fan_mode.has_value());
 Report21 report{};report.air=1;report.setpoints[0]=1800;
 climate.fan_mode=esphome::climate::CLIMATE_FAN_ON;climate.observed(&report,15.0f);
 assert(!climate.fan_mode.has_value() && !climate.has_custom_fan_mode());
 const auto count=climate.publications;
 climate.fan_mode=esphome::climate::CLIMATE_FAN_ON;climate.observed(&report,15.0f);
 assert(!climate.fan_mode.has_value() && climate.publications==count+1);
 climate.observed(nullptr,NAN);assert(!climate.fan_mode.has_value() && !climate.has_state());
}
static void enqueue_fragment(const Frame &packet,size_t offset,size_t count){
 auto it=std::find_if(fake_transfers.rbegin(),fake_transfers.rend(),[](const FakeTransfer &t){return t.ep==1;});
 assert(it!=fake_transfers.rend());std::memcpy(it->buffer,packet.bytes.data()+offset,count);driver->xfer_cb(0,1,0,count);
}
static void test_rx_clock_races(){
 for(uint32_t at:{uint32_t(1000),UINT32_MAX-1}){
  clean();{
   Fixture f;esphome::sensor::Sensor age;f.gateway.set_diagnostic_sensor(0,&age);
   const auto packet=frame();time_at(at-1000);f.gateway.loop();time_at(at);
   // Simulate a complete RX arriving just after the loop-entry time sample.
   fake_timer_hook=[&](){time_at(at+2);enqueue_fragment(packet,0,64);enqueue_fragment(packet,64,26);};
   f.gateway.loop();assert(f.available.state);
   // ESPHome's RTOS-clock offset must not affect the transport clock domain.
   fake_millis_bias=-10000;time_at(at+10002);f.gateway.loop();
   assert(f.available.state && age.has_state() && age.state>=10 && age.state<10.01f);
   fake_millis_bias=0;
  }
  clean();{
   Fixture f;const auto packet=frame();time_at(at);
   fake_timer_hook=[&](){time_at(at+2);enqueue_fragment(packet,0,64);};
   f.gateway.loop();assert(!f.available.state);
   // The 64-byte fragment must survive post-drain expiry and join the tail.
   time_at(at+3);enqueue_fragment(packet,64,26);f.gateway.loop();assert(f.climate.has_state() && f.climate.target_temperature==22);
   time_at(at+1003);f.gateway.loop();assert(f.available.state);
  }
 }
 clean();
}
static Frame report22();
static void test_navigation() {
 clean(); {
  Fixture f(false, true); stable(f.gateway);
  assert(f.gateway.request_navigation_test()); assert(!f.gateway.request_navigation_test());
  deferred(); assert(fake_transfers.back().size==8 && fake_transfers.back().buffer[4]==0x41);
  driver->xfer_cb(0,0x81,0,8); time_at(40200); f.gateway.loop();
  const auto partial = frame(); enqueue_fragment(partial,0,64); time_at(40250); f.gateway.loop();
  auto hello = frame(0x20); const uint8_t prefix[] = {0xFA,0xFD,0x29,0xFF,0x20,0x34,0x81,0x08,0x00,0x03,0x00,0x02,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x25,0x00,0x00,0x00,0x01};
  std::copy(prefix,prefix+sizeof(prefix),hello.bytes.begin()); seal(hello.bytes.data(),hello.size);
  receive(f.gateway,hello,40300); deferred();
  assert(fake_transfers.back().size==8 && fake_transfers.back().buffer[4]==0x40);
  driver->xfer_cb(0,0x81,0,8); time_at(40400); f.gateway.loop();
  receive(f.gateway,frame(),40500); receive(f.gateway,frame(),60500); receive(f.gateway,frame(),80500);
  assert(f.gateway.request_navigation_test());
 }
 clean(); {
  Fixture f(false,true); stable(f.gateway); assert(f.gateway.request_navigation_test()); deferred();
  driver->xfer_cb(0,0x81,0,8); time_at(40200); f.gateway.loop();
  auto count=in_count(); time_at(220200); f.gateway.loop();
  receive(f.gateway,frame(0x25),220300); assert(in_count()==count && !fake_deferred);
  assert(!f.gateway.request_navigation_test());
 }
}
static void test_direct_21_to_22_and_recovery_blocked_button() {
 clean(); {
  Fixture f(false,true); stable(f.gateway); assert(f.gateway.request_navigation_test()); deferred();
  driver->xfer_cb(0,0x81,0,8); time_at(40200); f.gateway.loop();
  receive(f.gateway,report22(),40300); assert(!fake_deferred);
  assert(!f.gateway.request_navigation_test()); assert(f.gateway.request_page22());
  assert(!f.gateway.request_page22());
 }
 clean(); {
  Fixture f(false,true); receive(f.gateway,report22(),100); assert(f.gateway.request_page22()); deferred();
  driver->xfer_cb(0,0x81,0,8); time_at(200); f.gateway.loop();
  auto page=frame(0x23); page.size=119; page.bytes[2]=119; page.bytes[117]=0xFE; seal(page.bytes.data(),page.size);
  receive(f.gateway,page,300); assert(f.gateway.request_page23());
 }
}
static void test_navigation_to_22() {
 clean(); {
  Fixture f(false,true); stable(f.gateway); assert(f.gateway.request_navigation_test()); deferred();
  driver->xfer_cb(0,0x81,0,8); time_at(40200); f.gateway.loop();
  receive(f.gateway,frame(0x20),40300); deferred();
  driver->xfer_cb(0,0x81,0,8); time_at(40400); f.gateway.loop();
  receive(f.gateway,report22(),40500); assert(f.gateway.request_page22());
  assert(!f.gateway.request_page22() && !f.gateway.request_navigation_test());
  deferred(); driver->xfer_cb(0,0x81,0,8); time_at(40600); f.gateway.loop();
  receive(f.gateway,report22(),60500); assert(!f.gateway.request_page22());
  receive(f.gateway,frame(),80500); receive(f.gateway,frame(),100500); receive(f.gateway,frame(),120500);
  receive(f.gateway,report22(),140500); assert(f.gateway.request_page22());
 }
}
static Frame report22() {
 auto f=frame(0x22); f.size=112; f.bytes[2]=112; f.bytes[39]=0; f.bytes[110]=0xFE; seal(f.bytes.data(),f.size); return f;
}
static void test_page22_manual() {
 clean(); {
  Fixture f(false,true); assert(!f.gateway.request_page22());
  receive(f.gateway,report22(),100); time_at(60101); assert(!f.gateway.request_page22());
  receive(f.gateway,report22(),60200); assert(f.gateway.request_page22()); assert(!f.gateway.request_page22());
  deferred(); const uint8_t expected[]={0xFD,0xFA,0x08,0xFF,0x42,0x22,0xFE,0xA0};
  assert(fake_transfers.back().size==8 && std::memcmp(fake_transfers.back().buffer,expected,8)==0);
  driver->xfer_cb(0,0x81,0,8); time_at(60300); f.gateway.loop(); const auto count=in_count();
  receive(f.gateway,frame(0x25),60400); assert(in_count()==count && !fake_deferred);
 }
 clean(); {
  Fixture f(false,true); receive(f.gateway,report22(),100); assert(f.gateway.request_page22()); deferred();
  time_at(90100); f.gateway.loop(); assert(!f.gateway.request_page22());
 }
}
static void test_page23_manual() {
 clean(); {
  Fixture f(false,true); assert(!f.gateway.request_page23());
  auto page=frame(0x23); page.size=119; page.bytes[2]=119; page.bytes[39]=0; page.bytes[117]=0xFE; seal(page.bytes.data(),page.size);
  receive(f.gateway,page,100); time_at(60101); assert(!f.gateway.request_page23());
  receive(f.gateway,page,60200); assert(f.gateway.request_page23()); assert(!f.gateway.request_page23());
  deferred(); const uint8_t expected[]={0xFD,0xFA,0x08,0xFF,0x43,0x23,0xFE,0x9E};
  assert(fake_transfers.back().size==8 && std::memcmp(fake_transfers.back().buffer,expected,8)==0);
  driver->xfer_cb(0,0x81,0,8); time_at(60300); f.gateway.loop(); const auto count=in_count();
  receive(f.gateway,frame(0x25),60400); assert(in_count()==count && !fake_deferred);
 }
}
static void test_direct23_and_ack() {
 clean(); {
  Fixture f(false,true); stable(f.gateway); assert(f.gateway.request_navigation_test()); deferred();
  driver->xfer_cb(0,0x81,0,8); time_at(40200); f.gateway.loop();
  auto page=frame(0x23); page.size=119; page.bytes[2]=119; page.bytes[117]=0xFE; seal(page.bytes.data(),page.size);
  receive(f.gateway,page,40300); assert(!fake_deferred); assert(f.gateway.request_ack(0x23));
  assert(!f.gateway.request_ack(0x24)); deferred(); const uint8_t expected[]={0xFD,0xFA,0x08,0xFF,0x43,0x23,0xFE,0x9E};
  assert(fake_transfers.back().size==8 && std::memcmp(fake_transfers.back().buffer,expected,8)==0);
  driver->xfer_cb(0,0x81,0,8); time_at(40400); f.gateway.loop(); receive(f.gateway,page,40500);
  assert(!f.gateway.request_ack(0x23)); time_at(45300); assert(f.gateway.request_ack(0x24));
  deferred(); assert(fake_transfers.back().buffer[4]==0x44 && fake_transfers.back().buffer[7]==0x9C);
 }
}
static void test_manual_pong() {
 clean(); {
  Fixture f(false,true); assert(!f.gateway.request_ack(0x4A));
  auto ping=frame(0x4A); ping.size=7; ping.bytes[2]=7; ping.bytes[5]=0xFE; seal(ping.bytes.data(),7);
  receive(f.gateway,ping,100); time_at(60101); assert(!f.gateway.request_ack(0x4A));
  receive(f.gateway,ping,60200); assert(f.gateway.request_ack(0x4A)); assert(!f.gateway.request_ack(0x4A));
  deferred(); const uint8_t expected[]={0xFD,0xFA,0x07,0xFF,0x13,0xFE,0xF2};
  assert(fake_transfers.back().size==7 && std::memcmp(fake_transfers.back().buffer,expected,7)==0);
  driver->xfer_cb(0,0x81,0,7); time_at(60300); f.gateway.loop(); receive(f.gateway,ping,60400);
  assert(!f.gateway.request_ack(0x4A)); time_at(65200); assert(f.gateway.request_ack(0x4A));
 }
 clean(); {
  Fixture f(false,true); auto other=frame(0x4A); receive(f.gateway,other,100); assert(!f.gateway.request_ack(0x4A));
 }
}
static void test_secondary_and_periodic_energy() {
 clean(); {
  Fixture f(false,true); ObservedSensor heating,total;f.gateway.set_secondary_sensor(14,&heating);f.gateway.set_secondary_sensor(15,&total);
  stable(f.gateway); f.gateway.set_energy_poll_interval(3600000);
  receive(f.gateway,frame(),3600000);receive(f.gateway,frame(),3620000);receive(f.gateway,frame(),3640000);
  assert(fake_deferred);deferred();assert(fake_transfers.back().buffer[4]==0x45);
  assert(!f.gateway.request_ack(0x24));driver->xfer_cb(0,0x81,0,8);time_at(3640100);f.gateway.loop();
  Frame energy{};energy.size=sizeof(capture_26);std::copy(capture_26,capture_26+sizeof(capture_26),energy.bytes.begin());
  receive(f.gateway,energy,3640200);assert(heating.state==3145 && total.state==3264);
  time_at(3645000);f.gateway.loop();assert(fake_deferred);deferred();assert(fake_transfers.back().buffer[4]==0x46);
  driver->xfer_cb(0,0x81,0,8);time_at(3645100);f.gateway.loop();
  receive(f.gateway,frame(),3645200);receive(f.gateway,frame(),3665200);receive(f.gateway,frame(),3685200);
  assert(heating.state==3145 && !fake_deferred);
 }
}
static void test_write_limits_and_secondary_availability() {
 clean(); {
  Fixture f(true); auto limits=report22(); limits.bytes[9]=0x40;limits.bytes[10]=6;limits.bytes[11]=0x60;limits.bytes[12]=9;seal(limits.bytes.data(),limits.size);
  receive(f.gateway,limits,50);stable(f.gateway);f.gateway.request_setpoint(0,25);assert(!fake_deferred);
  f.gateway.request_setpoint(0,24);assert(fake_deferred);deferred();
  driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();assert(f.last_command.state!="confirmed_by_readback");
  receive(f.gateway,frame(0x21,2400),40300);time_at(41300);f.gateway.loop();assert(f.climate.target_temperature==24);
  receive(f.gateway,report22(),41400);time_at(42500);f.gateway.loop();assert(f.available.state);
  f.gateway.request_setpoint(0,23);assert(!fake_deferred);
 }
}
static void test_ack_event_order_and_cancellation() {
 clean(); {
  Fixture f(false,true); stable(f.gateway); assert(f.gateway.request_ack(0x23)); deferred();
  receive(f.gateway,frame(),40200); // A report before TX_DONE cannot complete the transaction.
  assert(!f.gateway.request_ack(0x24));
  driver->xfer_cb(0,0x81,0,8); time_at(40300);f.gateway.loop();
  time_at(45100);assert(!f.gateway.request_ack(0x24));
  receive(f.gateway,frame(),45200);assert(f.gateway.request_ack(0x24));
 }
 clean(); {
  Fixture f(false,true);stable(f.gateway);assert(f.gateway.request_ack(0x23));deferred();
  time_at(130100);f.gateway.loop();assert(!f.gateway.request_ack(0x24));
 }
 clean(); {
  Fixture f(false,true);stable(f.gateway);assert(f.gateway.request_ack(0x23));deferred();
  driver->xfer_cb(0,0x81,0,8);time_at(40200);f.gateway.loop();
  time_at(220100);f.gateway.loop();assert(!f.gateway.request_ack(0x24));
  receive(f.gateway,frame(),220200);assert(f.gateway.request_ack(0x24));
 }
 clean(); {
  Fixture f(false,true);stable(f.gateway);assert(f.gateway.request_ack(0x23));deferred();
  fake_suspended=true;time_at(40200);f.gateway.loop();assert(!f.gateway.request_ack(0x24));fake_suspended=false;
 }
}
static void test_framing_after_confirmed_usb_delivery() {
 for(bool deliver : {false,true}) {
  clean(); {
   Fixture f(true);stable(f.gateway);f.gateway.request_setpoint(0,24);deferred();
   if(deliver){driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();}
   const auto stops=fake_uninstalls;auto damaged=frame();damaged.bytes[89]^=1;
   receive(f.gateway,damaged,40211);
   if(deliver) {
    assert(fake_uninstalls==stops && usb::running());const auto count=in_count();
    f.gateway.request_setpoint(0,23);assert(!fake_deferred && in_count()==count);
    time_at(41211);f.gateway.loop();assert(f.last_command.state=="awaiting_readback");
    receive(f.gateway,frame(0x21,2400),42000);time_at(43000);f.gateway.loop();
    assert(f.last_command.state=="confirmed_by_readback" && fake_uninstalls==stops);
   } else assert(fake_uninstalls==stops+1 && !usb::running());
  }
 }
 clean(); {
  Fixture f(true);stable(f.gateway);f.gateway.request_setpoint(0,24);deferred();
  driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();
  auto damaged=frame();damaged.bytes[89]^=1;receive(f.gateway,damaged,50000);
  receive(f.gateway,damaged,90000);time_at(100200);f.gateway.loop();
  assert(f.last_command.state=="unconfirmed_no_retry" && usb::running());
 }
}
static void test_captured_write_readbacks() {
 const uint8_t *bad[]={write_0_rejected,write_1_rejected,write_2_rejected};
 const uint8_t *good[]={write_0_readback,write_1_readback,write_2_readback};
 const uint16_t expected[]={2000,1950,1850};
 for(unsigned zone=0;zone<3;zone++) {
  clean(); {
   Fixture f(true);f.gateway.enable_zone(zone);stable(f.gateway);
   f.gateway.request_setpoint(zone,expected[zone]/100.0f);deferred();
   driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();const auto stops=fake_uninstalls;
   Frame rejected{},readback{};rejected.size=readback.size=90;
   std::copy(bad[zone],bad[zone]+90,rejected.bytes.begin());std::copy(good[zone],good[zone]+90,readback.bytes.begin());
   assert(!valid_frame(rejected.bytes.data(),90) && valid_frame(readback.bytes.data(),90));
   for(unsigned i=0;i<90;i++)if(rejected.bytes[i]!=readback.bytes[i])assert(i==13+zone*2 || i==14+zone*2);
   assert(rejected.bytes[89]==readback.bytes[89] && readback.bytes[86]==10);
   receive(f.gateway,rejected,40211);assert(usb::running() && fake_uninstalls==stops);
   receive(f.gateway,readback,40349);time_at(41400);f.gateway.loop();
   assert(f.last_command.state=="confirmed_by_readback" && fake_uninstalls==stops);
   assert(!fake_deferred); // No replay after rejection/readback.
  }
 }
}
static void test_fast_successive_writes_and_status() {
 clean(); {
  Fixture f(true);esphome::binary_sensor::BinarySensor writes;
  f.gateway.set_diagnostic_binary(4,&writes);stable(f.gateway);
  assert(writes.state && f.status.state=="ready");
  for(unsigned i=0;i<3;i++) {
   uint32_t at=41000+i*3000;time_at(at);
   const uint16_t target=uint16_t(i%2?2300:2400);
   f.gateway.request_setpoint(0,target/100.0f);
   assert(fake_deferred && !writes.state && f.status.state=="usb_pending");deferred();
   driver->xfer_cb(0,0x81,0,88);time_at(at+100);f.gateway.loop();
   auto bad=frame();bad.bytes[89]^=1;receive(f.gateway,bad,at+110);
   assert(usb::running() && !writes.state);
   receive(f.gateway,frame(0x21,target),at+1200);
   assert(writes.state && f.status.state=="ready" && f.last_command.state=="confirmed_by_readback");
   assert(!fake_deferred);
  }
  time_at(50000);f.gateway.request_setpoint(0,23);assert(fake_deferred);deferred();
  driver->xfer_cb(0,0x81,0,88);time_at(50100);f.gateway.loop();
  receive(f.gateway,frame(0x21,2300),50200);time_at(51200);f.gateway.loop();
  assert(writes.state && f.status.state=="ready"); // successor without rejection
  receive(f.gateway,report22(),53000);receive(f.gateway,frame(),54000);
  assert(!writes.state && f.status.state!="ready");
  f.gateway.request_setpoint(0,23);assert(!fake_deferred);
 }
}
static void test_fast_write_partial_timeout() {
 clean(); {
  Fixture f(true);esphome::binary_sensor::BinarySensor writes;
  f.gateway.set_diagnostic_binary(4,&writes);stable(f.gateway);
  f.gateway.request_setpoint(0,24);deferred();
  driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();
  auto bad=frame();bad.bytes[89]^=1;receive(f.gateway,bad,40210);
  time_at(40300);enqueue_fragment(frame(),0,64);f.gateway.loop();
  time_at(41801);f.gateway.loop(); // expiry without any new USB packet
  receive(f.gateway,frame(0x21,2400),42000);time_at(43000);f.gateway.loop();
  assert(f.last_command.state=="confirmed_by_readback" && !writes.state && f.status.state!="ready");
  assert(usb::running() && !fake_deferred); // readback remains valid, aptitude is revoked
 }
}
static void test_diagnostic_classification_and_age_cadence() {
 clean(); {
  Fixture f;esphome::sensor::Sensor legacy,interruptions,errors;
  f.gateway.set_diagnostic_sensor(3,&legacy);f.gateway.set_diagnostic_sensor(17,&interruptions);f.gateway.set_diagnostic_sensor(18,&errors);
  for(const uint8_t *bytes:{write_0_rejected,write_1_rejected,write_2_rejected}) {
   Frame bad{};bad.size=90;std::copy(bytes,bytes+90,bad.bytes.begin());receive(f.gateway,bad,100);
  }
  Frame energy{};energy.size=175;std::copy(energy_current_capture,energy_current_capture+175,energy.bytes.begin());
  time_at(200);enqueue_fragment(frame(),0,64);f.gateway.loop();receive(f.gateway,energy,201);
  time_at(300);enqueue_fragment(energy,0,64);f.gateway.loop();receive(f.gateway,frame(),301);
  time_at(1301);f.gateway.loop();
  assert(legacy.state==5 && interruptions.state==2 && errors.state==3);
 }
 for(uint32_t start:{10000U,UINT32_MAX-5000}) {
  clean(); {
   Fixture f;esphome::sensor::Sensor age,last;
   f.gateway.set_diagnostic_sensor(0,&age);f.gateway.set_diagnostic_sensor(16,&last);
   receive(f.gateway,frame(),start);assert(age.state==0 && last.state==0);
   auto count=age.publications, other=last.publications;
   for(uint32_t dt=1000;dt<10000;dt+=1000) {
    time_at(start+dt);f.gateway.loop();
    assert(age.publications==count && last.publications==other);
   }
   time_at(start+10000);f.gateway.loop();assert(age.state==10 && last.state==10);
   assert(age.publications==count+1 && last.publications==other+1);
   // Internal freshness is checked every loop, independent of age publication.
   time_at(start+60000);f.gateway.loop();assert(f.available.state);
   time_at(start+60001);f.gateway.loop();
   assert(age.state==60 && last.state==60); // next age sample not due yet
   // Binary diagnostics retain their usual one-second cadence.
   time_at(start+61001);f.gateway.loop();assert(!f.available.state);
  }
 }
}
int main(){
 uint8_t n;driver=usbd_app_driver_get_cb(&n);
 test_fast_write_partial_timeout();
 test_fast_successive_writes_and_status();
 test_diagnostic_classification_and_age_cadence();
 test_direct_21_to_22_and_recovery_blocked_button();
 test_navigation_to_22();
 test_secondary_and_periodic_energy();
 test_write_limits_and_secondary_availability();
 test_ack_event_order_and_cancellation();
 test_framing_after_confirmed_usb_delivery();
 test_captured_write_readbacks();
 test_manual_pong();
 test_direct23_and_ack();
 test_page23_manual();
 test_page22_manual();
 test_navigation();
 test_rx_clock_races();test_no_fan_modes();test_full_reset();test_report21_entities();test_rejections();
 clean();{
  Fixture f;assert(std::isnan(f.climate.target_temperature) && !f.climate.has_state());stable(f.gateway);
  assert(f.climate.target_temperature==22 && f.available.state && f.status.state=="ready_read_only");
  assert(!f.candidate.has_state() && std::isnan(f.climate.current_temperature));
  f.gateway.request_setpoint(0,24);assert(fake_deferred==nullptr && in_count()==0 && f.climate.target_temperature==22);
  time_at(102000);f.gateway.loop();assert(std::isnan(f.climate.target_temperature) && !f.climate.has_state() && !f.available.state);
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
  assert(!f.available.state && std::isnan(f.climate.target_temperature) && !f.climate.has_state());
  assert(f.status.state=="usb_reconnecting" && !f.gateway.request_usb_reconnect());
  assert(fake_disconnects==disconnects);time_at(40500);deferred();
  time_at(41499);f.gateway.loop();assert(!fake_deferred && fake_connects==connects);
  time_at(41500);f.gateway.loop();assert(fake_deferred);deferred();
  assert(fake_disconnects==disconnects+1 && fake_connects==connects+1);
  // A cached configured state must not turn this into a successful mount.
  assert(fake_mounted && !usb::mounted());time_at(42500);f.gateway.loop();assert(f.status.state=="usb_not_mounted");
  tinyusb_event_t mounted{};mounted.id=TINYUSB_EVENT_ATTACHED;fake_config.event_cb(&mounted,nullptr);
  receive(f.gateway,frame(),42600);assert(f.climate.target_temperature==22);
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
  assert(f.climate.target_temperature==22);driver->xfer_cb(0,0x81,0,88);time_at(41200);f.gateway.loop();
  assert(f.last_command.state=="awaiting_readback");receive(f.gateway,frame(0x21,2400),60100);
  assert(f.climate.target_temperature==24 && f.last_command.state=="confirmed_by_readback");
  f.gateway.request_setpoint(0,23);deferred();const auto before=in_count();const auto stopped=fake_uninstalls;
  fake_suspended=true;time_at(60200);f.gateway.loop();assert(fake_uninstalls==stopped+1 && !usb::running());
  assert(std::isnan(f.climate.target_temperature));fake_suspended=false;time_at(91200);f.gateway.loop();open_interfaces();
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
  assert(!usb::running() && std::isnan(f.climate.target_temperature));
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
