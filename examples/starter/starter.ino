// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include <Arduino.h>
#include "App.h"

static starter::App app;
static bool ready = false;

void setup() {
    Serial.begin(115200);
    const auto error = app.begin();
    ready = error == ESP_OK;
    if (!ready) {
        Serial.printf("Starter initialization failed: %s\n", esp_err_to_name(error));
    }
}

void loop() {
    if (ready) {
        const auto error = app.update();
        if (error != ESP_OK) {
            Serial.printf("Display refresh failed: %s\n", esp_err_to_name(error));
        }
    }
    delay(5);
}
