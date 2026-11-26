#pragma once
#include <cstdint>
#include <functional>
#include <utility>
inline int64_t fake_time{0};
inline int32_t fake_millis_bias{0};
inline std::function<void()> fake_timer_hook;
inline int64_t esp_timer_get_time() {
 auto sampled=fake_time;auto hook=std::move(fake_timer_hook);fake_timer_hook=nullptr;
 if(hook)hook();return sampled;
}
