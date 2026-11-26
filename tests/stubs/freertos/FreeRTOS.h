#pragma once
#include <cstddef>
constexpr int pdTRUE = 1;
struct portMUX_TYPE {};
#define portMUX_INITIALIZER_UNLOCKED {}
inline unsigned fake_isr_critical_entries{0};
inline void portENTER_CRITICAL(portMUX_TYPE *){}
inline void portEXIT_CRITICAL(portMUX_TYPE *){}
inline void portENTER_CRITICAL_ISR(portMUX_TYPE *){fake_isr_critical_entries++;}
inline void portEXIT_CRITICAL_ISR(portMUX_TYPE *){}
