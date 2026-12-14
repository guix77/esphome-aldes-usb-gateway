#pragma once
#include "esphome/fake.h"
namespace esphome::uart {
enum class UARTFlushResult { UART_FLUSH_RESULT_SUCCESS, UART_FLUSH_RESULT_TIMEOUT, UART_FLUSH_RESULT_FAILED, UART_FLUSH_RESULT_ASSUMED_SUCCESS };
class UARTComponent {
 public:
  virtual ~UARTComponent() = default;
  virtual void write_array(const uint8_t *, size_t) = 0;
  virtual bool read_array(uint8_t *, size_t) = 0;
  virtual size_t available() = 0;
  virtual UARTFlushResult flush() = 0;
};
class UARTDevice {
 public:
  void set_uart_parent(UARTComponent *parent) { parent_ = parent; }
  void write_array(const uint8_t *p, size_t n) { parent_->write_array(p,n); }
  bool read_array(uint8_t *p, size_t n) { return parent_->read_array(p,n); }
  size_t available() { return parent_->available(); }
  UARTFlushResult flush() { return parent_->flush(); }
 protected: UARTComponent *parent_{nullptr};
};
}
