// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include <Arduino.h>
#include "Runner.h"

void setup() {
    Serial.begin(115200);
    delay(500);
    factory::run();
}

void loop() {
    delay(1000);
}
