// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include <Tickey.h>
#include <cstdio>

static void inspectStorage() {
    const auto error = Tickey.storage.begin(); // Never formats by default.
    if (error != ESP_OK) {
        printf("External flash: %s\n", esp_err_to_name(error));
        return;
    }
    tickey::ExternalFlash::Info info;
    ESP_ERROR_CHECK(Tickey.storage.info(info));
    printf("%s: %llu bytes, sector %lu bytes\n", Tickey.storage.basePath(),
           (unsigned long long)info.capacityBytes, (unsigned long)info.sectorBytes);
    // fopen("/galleryfs/my-project/data.bin", "rb") reads files without copying.
    // Close every FILE/stream before sync(), end(), or Tickey.sleepFor().
    ESP_ERROR_CHECK(Tickey.storage.end());
}

void setup() {
    Serial.begin(115200);
    tickey::Options options;
    options.screen = false;
    options.nfc = false;
    options.power = false;
    ESP_ERROR_CHECK(Tickey.begin(options));
    inspectStorage();
}

void loop() {
    delay(100);
}
