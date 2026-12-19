#pragma once
#include <cstdint>
inline int64_t nowUs = 0;
inline int64_t esp_timer_get_time() {
    return nowUs;
}
