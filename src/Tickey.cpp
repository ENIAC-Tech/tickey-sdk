// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "Tickey.h"
#include "FaultState.h"
#include "esp_sleep.h"

tickey::Device Tickey;

namespace tickey {

esp_err_t Device::begin(const Options& options) {
    auto error = detail::initializeFaultState();
    if (error != ESP_OK) {
        return error;
    }
    error = buttons.begin();
    if (error != ESP_OK) {
        return error;
    }

    // Initialize the charger first so NFC can reuse its I2C bus.
    if (options.power) {
        error = power.begin();
        if (error != ESP_OK) {
            return error;
        }
    }
    if (options.nfc) {
        error = nfc.begin();
        if (error != ESP_OK) {
            return error;
        }
    }
    if (options.storage) {
        error = storage.begin();
        if (error != ESP_OK) {
            return error;
        }
    }
    return options.screen ? screen.begin() : ESP_OK;
}

esp_err_t Device::sleepFor(uint32_t seconds) {
    if (seconds == 0) {
        return ESP_ERR_INVALID_ARG;
    }
    if (storage.mounted()) {
        const auto error = storage.sync();
        if (error != ESP_OK) {
            return error;
        }
    }
    auto error = screen.sleep();
    if (error != ESP_OK) {
        return error;
    }
    error = esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    if (error != ESP_OK) {
        return error;
    }
    error = esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(seconds) * 1000000);
    if (error != ESP_OK) {
        return error;
    }
    esp_deep_sleep_start();
    return ESP_FAIL;
}

} // namespace tickey
