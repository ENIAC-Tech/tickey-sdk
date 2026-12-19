// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#ifdef ARDUINO
#include "../starter.ino"
#else
#include "../App.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

extern "C" void app_main() {
    starter::App app;
    const auto error = app.begin();
    if (error != ESP_OK) {
        ESP_LOGE("starter", "Initialization failed: %s", esp_err_to_name(error));
        return;
    }

    for (;;) {
        const auto refresh = app.update();
        if (refresh != ESP_OK) {
            ESP_LOGE("starter", "Display refresh failed: %s", esp_err_to_name(refresh));
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}
#endif
