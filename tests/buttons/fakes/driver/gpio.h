#pragma once
#include <cstdint>
#include "esp_err.h"

enum gpio_num_t { GPIO_NUM_0, GPIO_NUM_1, GPIO_NUM_2 };
enum {
    GPIO_MODE_INPUT,
    GPIO_PULLUP_ENABLE,
    GPIO_PULLUP_DISABLE,
    GPIO_PULLDOWN_ENABLE,
    GPIO_PULLDOWN_DISABLE
};
struct gpio_config_t {
    uint64_t pin_bit_mask;
    int mode;
    int pull_up_en;
    int pull_down_en;
};
inline int level[3] = {1, 0, 0};
inline int gpio_get_level(gpio_num_t pin) {
    return level[pin];
}
inline esp_err_t gpio_config(const gpio_config_t*) {
    return ESP_OK;
}
