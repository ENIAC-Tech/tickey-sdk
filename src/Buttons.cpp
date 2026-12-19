// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "Buttons.h"

#include <stddef.h>
#include "driver/gpio.h"
#include "esp_timer.h"

namespace tickey {
namespace {

struct KeyInput {
    gpio_num_t pin;
    bool activeLow;
};

// Back is pulled up, unlike Up and Down, which are pulled down.
constexpr KeyInput keyInputs[] = {{GPIO_NUM_0, true}, {GPIO_NUM_1, false}, {GPIO_NUM_2, false}};
constexpr size_t keyCount = sizeof(keyInputs) / sizeof(keyInputs[0]);
constexpr int64_t debounceMicroseconds = 25000;

bool readKey(const KeyInput& input) {
    return bool(gpio_get_level(input.pin)) != input.activeLow;
}

} // namespace

esp_err_t Buttons::begin() {
    for (size_t index = 0; index < keyCount; ++index) {
        const auto& input = keyInputs[index];
        gpio_config_t config = {};
        config.pin_bit_mask = 1ULL << input.pin;
        config.mode = GPIO_MODE_INPUT;
        config.pull_up_en = input.activeLow ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE;
        config.pull_down_en = input.activeLow ? GPIO_PULLDOWN_DISABLE : GPIO_PULLDOWN_ENABLE;
        const auto error = gpio_config(&config);
        if (error != ESP_OK) {
            return error;
        }
        const bool down = readKey(input);
        states_[index] = {down, down, false, false, esp_timer_get_time(), esp_timer_get_time()};
    }
    return ESP_OK;
}

void Buttons::update() {
    const auto now = esp_timer_get_time();
    for (size_t index = 0; index < keyCount; ++index) {
        auto& state = states_[index];
        state.press = false;
        state.release = false;

        const bool raw = readKey(keyInputs[index]);
        if (raw != state.raw) {
            state.raw = raw;
            state.changed = now;
        }
        if (raw != state.stable && now - state.changed >= debounceMicroseconds) {
            state.stable = raw;
            state.press = raw;
            state.release = !raw;
            if (raw) {
                state.since = now;
            }
        }
    }
}

bool Buttons::pressed(Key key) const {
    const auto index = static_cast<size_t>(key);
    return index < keyCount && states_[index].press;
}

bool Buttons::released(Key key) const {
    const auto index = static_cast<size_t>(key);
    return index < keyCount && states_[index].release;
}

bool Buttons::down(Key key) const {
    const auto index = static_cast<size_t>(key);
    return index < keyCount && states_[index].stable;
}

uint32_t Buttons::heldMs(Key key) const {
    if (!down(key)) {
        return 0;
    }
    return static_cast<uint32_t>((esp_timer_get_time() - states_[static_cast<size_t>(key)].since) /
                                 1000);
}

} // namespace tickey
