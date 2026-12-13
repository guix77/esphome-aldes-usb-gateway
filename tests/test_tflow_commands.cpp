// SPDX-License-Identifier: MIT
#include "tflow.h"
#include "usb_descriptors.h"
#include "fixtures/tflow_reports.h"
#include "tinyusb.h"
#include "freertos/queue.h"
#include "nvs.h"
#include <algorithm>
#include <cassert>
#include <cstring>
#include <iostream>
using namespace esphome::aldes_usb;
static const usbd_class_driver_t *driver;
class TestNumber : public TFlowNumber { public: using TFlowNumber::control; };
class TestMode : public TFlowModeSelect { public: using TFlowModeSelect::control; size_t index() const { return active_index_; } };
static void open_interfaces() {
  assert(driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+9),58)==35);
  assert(driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+44),23)==23);
}
static void mount() {
  fake_mounted=true;
  tinyusb_event_t event{};event.id=TINYUSB_EVENT_ATTACHED;fake_config.event_cb(&event,nullptr);
  open_interfaces();
}
static void packet(const uint8_t *data,size_t size) {
  auto it=std::find_if(fake_transfers.rbegin(),fake_transfers.rend(),[](const FakeTransfer &t){return t.ep==1;});
  assert(it!=fake_transfers.rend());if(size)std::memcpy(it->buffer,data,size);
  driver->xfer_cb(0,1,XFER_RESULT_SUCCESS,size);
}
static void report(TFlowUSB &t,float temperature=56,uint8_t mode=1) {
  auto bytes=tflow_fixtures::PYTHON_EXAMPLE;
  bytes[8]=uint8_t((temperature+20)*2);bytes[6]=mode;
  unsigned sum=0;for(size_t i=0;i<76;i++)sum+=bytes[i];bytes[76]=uint8_t(0U-sum);
  fake_time+=1000;packet(bytes.data(),64);packet(bytes.data()+64,13);t.loop();
}
static unsigned tx_count() {
  return std::count_if(fake_transfers.begin(),fake_transfers.end(),[](const FakeTransfer &t){return t.ep==0x81;});
}
static void arm() { assert(fake_deferred);auto callback=fake_deferred;fake_deferred=nullptr;callback(nullptr); }
static void delivered(TFlowUSB &t) {
  arm();assert(fake_transfers.back().ep==0x81 && fake_transfers.back().size==10);
  driver->xfer_cb(0,0x81,XFER_RESULT_SUCCESS,10);t.loop();
}
int main() {
  uint8_t count;driver=usbd_app_driver_get_cb(&count);assert(count==1);fake_mounted=true;fake_time=1000000;
  const auto nvs_before=fake_nvs_durable;const auto preferences_before=esphome::fake_preferences;
  TFlowUSB t;TestNumber target,comfort,vacation;TestMode mode;esphome::sensor::Sensor observed;
  esphome::text_sensor::TextSensor result;
  for(auto *n:{&target,&comfort,&vacation})n->set_parent(&t);
  comfort.set_kind(1);vacation.set_kind(2);mode.set_parent(&t);mode.options={"Auto","Boost","Comfort","Vacation"};
  t.set_setpoint(&target);t.set_comfort_days(&comfort);t.set_vacation_days(&vacation);t.set_mode(&mode);
  t.set_sensor(uint8_t(tflow::Field::SETPOINT),&observed);t.set_last_command(&result);
  t.setup();open_interfaces();assert(tx_count()==0 && fake_deferred==nullptr);
  assert(comfort.state==1 && vacation.state==2 && !target.has_state() && !mode.has_state());
  assert(!t.request_temperature(52.5));assert(!t.request_mode(2));
  comfort.control(254);vacation.control(31);assert(comfort.state==254 && vacation.state==31 && !fake_deferred);
  for(float days:{0.0f,255.0f,1.5f,NAN,INFINITY})assert(!t.request_days(1,days));
  assert(comfort.state==254);assert(!t.request_days(0,1));
  report(t);assert(target.state==56 && target.has_state() && mode.has_state() && observed.state==56);
  for(float value:{45.0f,49.5f,65.5f,52.25f,NAN,INFINITY})assert(!t.request_temperature(value));
  assert(!t.request_mode(0) && !t.request_mode(5));
  target.control(52.5);assert(target.state==52.5 && observed.state==56 && fake_deferred);
  assert(result.state.find("Optimistic")!=std::string::npos);
  assert(!t.request_mode(2));assert(target.state==52.5);
  report(t);assert(target.state==52.5 && observed.state==56); // Old telemetry cannot cancel optimism.
  arm();assert(fake_transfers.back().buffer[4]==0x69 && fake_transfers.back().buffer[9]==0xB5);
  report(t,52.5); // Matching telemetry before USB completion cannot confirm.
  assert(result.state.find("Confirmed")==std::string::npos);
  driver->xfer_cb(0,0x81,XFER_RESULT_SUCCESS,10);t.loop();
  assert(result.state=="Sent. Waiting for telemetry confirmation.");
  report(t,56);assert(target.state==52.5);
  report(t,52.5);assert(result.state=="Confirmed by telemetry." && target.state==52.5);
  // Comfort/Vacation parameters are local drafts, never device states.
  mode.control("Comfort");comfort.control(2);arm();assert(fake_transfers.back().buffer[5]==3 && fake_transfers.back().buffer[7]==254);
  driver->xfer_cb(0,0x81,XFER_RESULT_SUCCESS,10);t.loop();report(t,52.5,3);
  assert(result.state.find("Duration not confirmed")!=std::string::npos && comfort.state==2);
  mode.control("Vacation");delivered(t);report(t,52.5,4);
  assert(vacation.state==31 && result.state.find("Duration not confirmed")!=std::string::npos);
  // Unknown codes remain raw telemetry, with no invented select value.
  report(t,52.5,5);assert(mode.has_state() && mode.index()==3);
  mode.control("garbage");assert(!fake_deferred);
  report(t,52.5,2);report(t,52.5,1);assert(mode.has_state() && mode.index()==0); // Natural Boost -> Auto.
  assert(t.request_temperature(60));delivered(t);report(t,56);
  fake_time+=30000000;t.loop();assert(target.state==56 && result.state.find("timeout")!=std::string::npos);
  unsigned sent=tx_count();for(unsigned i=0;i<3;i++){report(t);assert(tx_count()==sent && !fake_deferred);}
  // A pre-delivery partial report cannot confirm when its tail arrives later.
  assert(t.request_temperature(60));auto partial=tflow_fixtures::PYTHON_EXAMPLE;partial[8]=160;
  unsigned checksum=0;for(size_t i=0;i<76;i++)checksum+=partial[i];partial[76]=uint8_t(0U-checksum);
  packet(partial.data(),64);t.loop();delivered(t);packet(partial.data()+64,13);t.loop();
  assert(result.state=="Sent. Waiting for telemetry confirmation." && target.state==60);
  report(t,60);assert(result.state=="Confirmed by telemetry.");report(t);
  // Matching readback arriving at the deadline cannot silently confirm late.
  assert(t.request_temperature(60));delivered(t);fake_time+=30000000;report(t,60);
  assert(result.state.find("Unconfirmed")!=std::string::npos);report(t);
  // USB failure resynchronizes to the last observed state, with no retry.
  assert(t.request_temperature(60));fake_claim=false;arm();fake_claim=true;t.loop();
  assert(target.state==56 && result.state.find("failed")!=std::string::npos && !fake_deferred);
  // Counter loss before deferred execution must reject TX even before loop().
  assert(t.request_temperature(60));driver->xfer_cb(0,1,1,0);sent=tx_count();arm();assert(tx_count()==sent);
  t.loop();assert(target.has_state() && target.state==56);report(t);assert(target.state==56);
  // Loss before the callback runs removes the deferred command entirely.
  assert(t.request_temperature(60));unsigned stops=fake_uninstalls;driver->xfer_cb(0,1,1,0);t.loop();
  assert(fake_uninstalls==stops+1 && !fake_deferred && target.has_state() && target.state==56);
  assert(!t.request_temperature(60));mount();t.loop();report(t);assert(target.state==56);
  // Armed IN cannot survive a transport loss and be delivered by a later host poll.
  assert(t.request_temperature(60));arm();stops=fake_uninstalls;driver->reset(0);t.loop();
  assert(target.has_state() && target.state==56);mount();t.loop();report(t);assert(!fake_deferred);
  // A reset clears the armed endpoint itself; no stale request is submitted again.
  assert(tx_count()>=sent);assert(fake_uninstalls>=stops);
  // An armed request on suspend needs a controller stop, not merely a state clear.
  assert(t.request_temperature(60));arm();stops=fake_uninstalls;fake_suspended=true;t.loop();
  assert(fake_uninstalls==stops+1 && target.has_state() && target.state==56);fake_suspended=false;mount();t.loop();report(t);
  // Deferred delivery timeout removes the callback; a later mount cannot replay it.
  assert(t.request_temperature(60));fake_time+=30000000;t.loop();assert(!fake_deferred && target.has_state() && target.state==56);
  mount();t.loop();report(t);sent=tx_count();assert(!fake_deferred);
  // Final queue overflow cancels an armed command even with no successor event.
  assert(t.request_temperature(60));arm();stops=fake_uninstalls;
  for(unsigned i=0;i<33;i++)packet(nullptr,0);
  t.loop();assert(fake_uninstalls==stops+1 && target.has_state() && target.state==56 && observed.has_state() && observed.state==56);
  mount();t.loop();report(t);sent=tx_count();
  // A standalone continuity gap also cancels a deferred command.
  assert(t.request_temperature(60));packet(nullptr,0);
  auto &raw=queue_storage[0]->values.front();usb::Event altered;std::memcpy(&altered,raw.data(),sizeof(altered));
  altered.continuity+=1;std::memcpy(raw.data(),&altered,sizeof(altered));t.loop();
  assert(!fake_deferred && target.has_state() && target.state==56);mount();t.loop();report(t);
  // Freshness expiry also cancels without requiring another RX event.
  assert(t.request_temperature(60));fake_time+=60001000;t.loop();assert(target.has_state() && target.state==56 && !fake_deferred);
  mount();t.loop();report(t);assert(tx_count()==sent);
  // The transport itself bounds delayed callbacks even while the component is not looping.
  assert(t.request_temperature(60));fake_time+=30000000;arm();assert(tx_count()==sent);t.loop();
  // A request near the freshness boundary expires in the deferred callback itself.
  report(t);fake_time+=59999000;assert(t.request_temperature(60));fake_time+=2000;
  sent=tx_count();arm();assert(tx_count()==sent);t.loop();assert(target.has_state() && target.state==56);
  for(auto model:{tflow::Model::HYGRO_PLUS,tflow::Model::NANO}) {
    report(t);t.set_model(model);
    for(float value:{45.0f,49.5f,65.5f})assert(!t.request_temperature(value));
    for(float value:{50.0f,65.0f}) {
      assert(t.request_temperature(value));delivered(t);report(t,value);
      assert(target.state==value && result.state=="Confirmed by telemetry.");
    }
  }
  // Confirmation timing is unsigned and works across the millisecond rollover.
  fake_time=int64_t(UINT32_MAX-1000)*1000;report(t,50);assert(t.request_temperature(52.5));delivered(t);
  fake_time+=10000000;report(t,52.5);assert(result.state=="Confirmed by telemetry.");
  // Invalid current fields cannot confirm from held observations or strand optimism.
  report(t,56,1);assert(t.request_temperature(60));delivered(t);
  report(t,107.5f,0); // Raw FF temperature and unknown mode.
  assert(target.state==60 && mode.index()==0 && result.state.find("Confirmed")==std::string::npos);
  fake_time+=60001000;t.loop();
  assert(target.has_state() && target.state==56 && !t.request_temperature(60) && !fake_deferred);
  report(t,56,1);assert(t.request_mode(2));delivered(t);report(t,56,0);
  assert(mode.index()==1 && result.state.find("Confirmed")==std::string::npos);
  fake_time+=60001000;t.loop();assert(mode.has_state() && mode.index()==0 && !t.request_mode(2));
  report(t,52.5f,1);
  assert(fake_nvs_durable==nvs_before && esphome::fake_preferences==preferences_before);
  assert(t.request_temperature(60));arm();const auto installs=fake_installs;
  t.on_shutdown();assert(!fake_deferred && target.has_state() && target.state==52.5f && fake_installs==installs);
  std::cout<<"PASS T.Flow commands: native entities, optimistic transactions, post-delivery confirmation, durations, unknowns, timeouts, losses, cancellation, no replay/NVS\n";
}
