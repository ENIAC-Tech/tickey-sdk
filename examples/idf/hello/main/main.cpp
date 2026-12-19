// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "Tickey.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

extern "C" void app_main() {
    // This example only needs the display and buttons.
    tickey::Options options;
    options.nfc = false;
    options.power = false;
    const auto error = Tickey.begin(options);
    if (error != ESP_OK) {
        ESP_LOGE("hello", "Initialization failed: %s", esp_err_to_name(error));
        return;
    }

    auto& canvas = Tickey.screen.canvas();
    canvas.setTextColor(uint8_t{3});  // Black in the TICKEY palette.
    canvas.setTextSize(3);
    canvas.setCursor(24, 32);
    canvas.print("Hello TICKEY");
    const auto refresh = Tickey.screen.refresh();
    if (refresh != ESP_OK) {
        ESP_LOGE("hello", "Refresh failed: %s", esp_err_to_name(refresh));
        return;
    }

    bool sleepRequested = false;
    for (;;) {
        Tickey.update();
        if (Tickey.buttons.pressed(tickey::Key::Up)) {
            ESP_LOGI("hello", "UP pressed");
        }
        // Attempt sleep once per long press, even if the driver reports an error.
        if (Tickey.buttons.released(tickey::Key::Back)) {
            sleepRequested = false;
        }
        if (!sleepRequested && Tickey.buttons.heldMs(tickey::Key::Back) >= 1500) {
            sleepRequested = true;
            const auto result = Tickey.sleepFor(60);
            ESP_LOGE("hello", "Sleep failed: %s", esp_err_to_name(result));
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}
