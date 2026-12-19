// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "FaultState.h"

#include <atomic>
#include "driver/gpio.h"
#include "esp_sleep.h"
#include "nvs.h"
#include "nvs_flash.h"

namespace tickey::detail {
namespace {

// Keep the panel disabled until a successful read clears the latch.
std::atomic<bool> fatalFault{true};
constexpr char faultNamespace[] = "tickey";
constexpr char faultKey[] = "fatal";
constexpr gpio_num_t panelReset = GPIO_NUM_21;

} // namespace

esp_err_t initializeFaultState() {
    // Preserve the latch even when NVS cannot be initialized.
    auto error = nvs_flash_init();
    if (error != ESP_OK) {
        return error;
    }

    nvs_handle_t handle;
    error = nvs_open(faultNamespace, NVS_READWRITE, &handle);
    if (error != ESP_OK) {
        return error;
    }

    uint8_t value = 0;
    error = nvs_get_u8(handle, faultKey, &value);
    nvs_close(handle);
    if (error != ESP_OK && error != ESP_ERR_NVS_NOT_FOUND) {
        return error;
    }

    fatalFault = value != 0;
    return fatalFault ? ESP_ERR_INVALID_STATE : ESP_OK;
}

bool faultActive() {
    return fatalFault;
}

[[noreturn]] void parkFault() {
    fatalFault = true;
    nvs_handle_t handle;
    if (nvs_open(faultNamespace, NVS_READWRITE, &handle) == ESP_OK) {
        nvs_set_u8(handle, faultKey, 1);
        nvs_commit(handle);
        nvs_close(handle);
    }

    // Park even if NVS is unavailable. Hold the panel in reset during sleep.
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    gpio_set_direction(panelReset, GPIO_MODE_OUTPUT);
    gpio_set_level(panelReset, 0);
    gpio_hold_en(panelReset);
    gpio_deep_sleep_hold_en();
    esp_deep_sleep_start();
    for (;;) {
    }
}

} // namespace tickey::detail
