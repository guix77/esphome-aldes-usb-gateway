// Host-only stream/policy test. Fixtures are generated from the existing navigation capture.
#include "native-cdc-acquisition.h"
#include "native_acquisition_fixtures.h"
#include <cassert>
#include <deque>
#include <iostream>
#include <vector>

using aldes_native_cdc_experiment::Acquisition;
enum class FlushResult { UART_FLUSH_RESULT_SUCCESS, UART_FLUSH_RESULT_TIMEOUT, UART_FLUSH_RESULT_FAILED };
struct Port {
  std::deque<uint8_t> rx;
  std::vector<std::vector<uint8_t>> tx;
  FlushResult result{FlushResult::UART_FLUSH_RESULT_SUCCESS};
  size_t available() const { return rx.size(); }
  bool read_array(uint8_t *out, size_t count) {
    assert(count <= rx.size());
    while (count--) { *out++ = rx.front(); rx.pop_front(); }
    return true;
  }
  void write_array(const uint8_t *bytes, size_t count) { tx.emplace_back(bytes, bytes + count); }
  FlushResult flush() const { return result; }
  void feed(const uint8_t *bytes, size_t count) { rx.insert(rx.end(), bytes, bytes + count); }
};
static void loop(Acquisition &a, Port &p, uint32_t at, bool mounted = true) {
  fake_time = int64_t(at) * 1000;
  Port *const port = &p;  // ESPHome id(aldes_rx) generates a const pointer.
  a.loop(*port, [=]() { return mounted; });
}
template<size_t N> static void receive(Acquisition &a, Port &p, const uint8_t (&frame)[N], uint32_t at) {
  p.feed(frame, N);loop(a, p, at);
}
template<size_t N> static void expect(const Port &p, size_t index, const uint8_t (&frame)[N]) {
  assert(p.tx.at(index) == std::vector<uint8_t>(frame, frame + N));
}
static bool logged(const char *text) {
  return std::any_of(fake_logs.begin(), fake_logs.end(), [&](const auto &line) { return line.find(text) != std::string::npos; });
}
static std::vector<uint8_t> k1_report(uint16_t target) {
  std::vector<uint8_t> report(rx_21,rx_21+sizeof(rx_21));
  report[13]=uint8_t(target);report[14]=uint8_t(target>>8);
  aldes_native_cdc_experiment::protocol::seal(report.data(),report.size());
  return report;
}
static void receive_k1(Acquisition &a, Port &p, uint16_t target, uint32_t at) {
  const auto report=k1_report(target);p.feed(report.data(),report.size());loop(a,p,at);
}
static void ready_k1(Acquisition &a, Port &p, uint16_t target) {
  receive_k1(a,p,target,0);receive_k1(a,p,target,20000);receive_k1(a,p,target,40000);
}
static void expect_k1(const Port &p,size_t index,float target) {
  aldes_native_cdc_experiment::protocol::Command command;
  assert(aldes_native_cdc_experiment::protocol::setpoint_command(0,target,command));
  assert(p.tx.at(index)==std::vector<uint8_t>(command.frame.bytes.begin(),command.frame.bytes.begin()+command.frame.size));
}
int main() {
  // Every split of a captured 175-byte report, including fragments shorter than a USB packet.
  for (size_t split = 1; split < sizeof(rx_25); split++) {
    Acquisition a;Port p;
    p.feed(rx_25, split);loop(a, p, 10);assert(p.tx.empty());
    p.feed(rx_25 + split, sizeof(rx_25) - split);loop(a, p, 11);
    assert(p.tx.size() == 1);expect(p, 0, ack_25);
    loop(a, p, 5000);assert(p.tx.size() == 1);  // No new report, no blind replay.
  }
  Acquisition a;Port p;
  receive(a,p,rx_20,0);expect(p,0,ack_20);
  receive(a,p,rx_25,100);assert(p.tx.size()==1);
  loop(a,p,5000);assert(p.tx.size()==1);  // The early report is stale by the end of cooldown.
  receive(a,p,rx_25,5000);expect(p,1,ack_25);
  receive(a,p,rx_26,10000);expect(p,2,ack_26);
  receive(a,p,rx_27,15000);expect(p,3,ack_27);
  receive(a,p,rx_28,20000);expect(p,4,ack_28);
  receive(a,p,rx_21,25000);receive(a,p,rx_21,45000);receive(a,p,rx_21,65000);
  assert(p.tx.size()==5 && logged("Acquisition: ready"));
  assert(logged("TX requested (USB delivery unconfirmed)") && logged("TX buffers drained; USB delivery remains unconfirmed"));
  assert(!logged("USB delivery confirmed"));
  for(uint8_t page:{0x21,0x22,0x23,0x24,0x4A}) {
    Acquisition passive;Port unsupported;
    uint8_t frame[]={0xFA,0xFD,7,0xFF,page,0xFE,0};
    aldes_native_cdc_experiment::protocol::seal(frame,sizeof(frame));
    unsupported.feed(frame,sizeof(frame));loop(passive,unsupported,0);assert(unsupported.tx.empty());
  }

  // Bad checksums and partial stream timeouts cannot authorize an ACK.
  Acquisition bad;Port broken;
  auto corrupt=std::vector<uint8_t>(rx_20,rx_20+sizeof(rx_20));corrupt[5]^=1;
  broken.feed(corrupt.data(),corrupt.size());loop(bad,broken,0);assert(broken.tx.empty());
  broken.feed(rx_20,10);loop(bad,broken,1);loop(bad,broken,1502);assert(broken.tx.empty());
  receive(bad,broken,rx_20,1503);assert(broken.tx.size()==1);

  // Adjacent complete frames are parsed, not mistaken for one USB packet.
  Acquisition joined;Port stream;
  stream.feed(rx_20,sizeof(rx_20));stream.feed(rx_25,sizeof(rx_25));loop(joined,stream,0);
  assert(stream.tx.size()==1);expect(stream,0,ack_25);

  // Recheck freshness after the preparation log, just like service_recovery_().
  Acquisition late;Port delayed;
  std::function<void()> delay_hook;
  delay_hook=[&]() {
    if (fake_logs.back().find("prepared from")!=std::string::npos) fake_time+=1501000;
    else fake_log_hook=delay_hook;
  };
  fake_log_hook=delay_hook;receive(late,delayed,rx_20,0);assert(delayed.tx.empty());fake_log_hook=nullptr;
  receive(late,delayed,rx_20,2000);assert(delayed.tx.size()==1);

  Acquisition budget;Port capped;
  for(unsigned i=0;i<10;i++) receive(budget,capped,rx_20,i*30000);
  assert(capped.tx.size()==10);receive(budget,capped,rx_20,300000);assert(capped.tx.size()==10);
  loop(budget,capped,3600000);assert(capped.tx.size()==10);  // Old evidence remains stale.
  receive(budget,capped,rx_20,3600000);assert(capped.tx.size()==11);

  Acquisition stalled;Port waiting;waiting.result=FlushResult::UART_FLUSH_RESULT_TIMEOUT;
  receive(stalled,waiting,rx_20,0);receive(stalled,waiting,rx_25,5000);assert(waiting.tx.size()==1);
  loop(stalled,waiting,90000);waiting.result=FlushResult::UART_FLUSH_RESULT_SUCCESS;
  receive(stalled,waiting,rx_25,90001);assert(waiting.tx.size()==1);
  Acquisition lost;Port unplugged;
  receive(lost,unplugged,rx_20,0);loop(lost,unplugged,1,false);
  receive(lost,unplugged,rx_25,5000);assert(unplugged.tx.size()==1);
  Acquisition stopped;Port shutdown;stopped.stop();receive(stopped,shutdown,rx_20,0);assert(shutdown.tx.empty());

  // The two manual buttons reuse the builder byte-for-byte; only fresh matching P21 confirms.
  Acquisition setting;Port controls;const auto mounted=[](){return true;};
  assert(!setting.request_k1(controls,mounted,false));
  ready_k1(setting,controls,1600);
  assert(!setting.request_k1(controls,mounted,true));
  assert(setting.request_k1(controls,mounted,false));expect_k1(controls,0,17);
  assert(!setting.request_k1(controls,mounted,false) && !setting.request_k1(controls,mounted,true));
  fake_logs.clear();receive_k1(setting,controls,1600,41000);
  assert(!logged("+1 C confirmed") && !setting.request_k1(controls,mounted,true));
  receive_k1(setting,controls,1700,42000);assert(logged("K1 +1 C confirmed by subsequent matching report 0x21"));
  assert(!setting.request_k1(controls,mounted,false));
  assert(setting.request_k1(controls,mounted,true));expect_k1(controls,1,16);
  fake_logs.clear();receive_k1(setting,controls,1700,43000);assert(!logged("restore confirmed"));
  receive_k1(setting,controls,1600,44000);assert(logged("K1 restore confirmed by subsequent matching report 0x21"));
  assert(!setting.request_k1(controls,mounted,true) && controls.tx.size()==2);

  for(uint16_t invalid:{0,1650,3000,65535}) {
    Acquisition refused;Port out;ready_k1(refused,out,invalid);
    assert(!refused.request_k1(out,mounted,false) && out.tx.empty());
  }
  Acquisition timeout;Port uncertain;ready_k1(timeout,uncertain,1600);
  assert(timeout.request_k1(uncertain,mounted,false));loop(timeout,uncertain,100001);
  fake_logs.clear();receive_k1(timeout,uncertain,1700,100002);
  receive_k1(timeout,uncertain,1700,120002);receive_k1(timeout,uncertain,1700,140002);
  assert(!logged("+1 C confirmed") && uncertain.tx.size()==1);
  assert(!timeout.request_k1(uncertain,mounted,false));
  assert(timeout.request_k1(uncertain,mounted,true));expect_k1(uncertain,1,16);
  assert(!logged("USB delivery confirmed"));
  std::cout << "PASS native CDC stream reconstruction, captured ACK route, guards, K1 +1/restore readbacks, uncertainty and no simulated USB delivery\n";
}
