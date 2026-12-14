#pragma once
#include "esphome/components/uart/uart.h"
#include <deque>
struct FakeUART : esphome::uart::UARTComponent {
  std::deque<uint8_t> rx;
  std::vector<std::vector<uint8_t>> writes;
  esphome::uart::UARTFlushResult result{esphome::uart::UARTFlushResult::UART_FLUSH_RESULT_SUCCESS};
  bool drop_write{false}, read_ok{true};
  std::function<void()> write_hook, flush_hook;
  void write_array(const uint8_t *p, size_t n) override {
    if (!drop_write) writes.emplace_back(p,p+n);
    if (write_hook) write_hook();
  }
  bool read_array(uint8_t *p, size_t n) override {
    if (!read_ok || n>rx.size()) return false;
    for (size_t i=0;i<n;i++) {p[i]=rx.front();rx.pop_front();}return true;
  }
  size_t available() override { return rx.size(); }
  esphome::uart::UARTFlushResult flush() override { if (flush_hook) flush_hook(); return result; }
  void receive(const uint8_t *p, size_t n) {rx.insert(rx.end(),p,p+n);}
};
