#pragma once
#include "esp_err.h"
using intr_handler_t=void (*)(void *);
using intr_handle_t=void *;
constexpr int ESP_INTR_FLAG_LOWMED=14;
constexpr int ESP_INTR_FLAG_IRAM=1024;
inline intr_handler_t fake_irq_handler{nullptr};
inline void *fake_irq_arg{nullptr};
inline int fake_irq_source{0},fake_irq_flags{0},fake_irq_result{ESP_OK};
inline intr_handle_t *fake_irq_ret{nullptr};
inline unsigned fake_irq_allocations{0};
extern "C" inline esp_err_t __real_esp_intr_alloc(int source,int flags,intr_handler_t handler,void *arg,intr_handle_t *ret) {
 fake_irq_allocations++;fake_irq_source=source;fake_irq_flags=flags;fake_irq_handler=handler;fake_irq_arg=arg;fake_irq_ret=ret;
 return fake_irq_result;
}
extern "C" esp_err_t __wrap_esp_intr_alloc(int,int,intr_handler_t,void *,intr_handle_t *);
