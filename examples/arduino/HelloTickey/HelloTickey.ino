// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include <Tickey.h>

static bool ready = false;

void setup() {
    Serial.begin(115200);
    tickey::Options options;
    options.nfc = false;
    options.power = false;
    const auto error = Tickey.begin(options);
    if (error != ESP_OK) {
        Serial.printf("Initialization failed: %s\n", esp_err_to_name(error));
        return;
    }

    // The built-in font works without a filesystem or additional assets.
    auto& canvas = Tickey.screen.canvas();
    canvas.setTextColor(uint8_t{3});  // Black in the TICKEY palette.
    canvas.setTextSize(3);
    canvas.setCursor(24, 32);
    canvas.print("Hello TICKEY");
    const auto refresh = Tickey.screen.refresh();
    if (refresh != ESP_OK) {
        Serial.printf("Refresh failed: %s\n", esp_err_to_name(refresh));
        return;
    }
    ready = true;
}

void loop() {
    if (ready) {
        Tickey.update();
        if (Tickey.buttons.pressed(tickey::Key::Up)) {
            Serial.println("UP pressed");
        }
    }
    delay(5);
}
