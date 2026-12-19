// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once
#include "DisplayTest.h"
#include "PowerTest.h"
#include "StorageTest.h"
#include "TagTest.h"
#include "esp_heap_caps.h"

namespace factory {
inline esp_err_t testMemory() {
    constexpr size_t bytes = 65536;
    logf("PSRAM %u bytes, sampling %u bytes",
         unsigned(heap_caps_get_total_size(MALLOC_CAP_SPIRAM)), unsigned(bytes));
    auto* buffer = static_cast<uint8_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!buffer) return ESP_ERR_NO_MEM;
    volatile uint8_t* sample = buffer;
    for (size_t i = 0; i < bytes; ++i) sample[i] = uint8_t(i ^ (i >> 8));
    bool ok = true;
    for (size_t i = 0; i < bytes; ++i) {
        if (sample[i] != uint8_t(i ^ (i >> 8))) ok = false;
    }
    heap_caps_free(buffer);
    return ok ? ESP_OK : ESP_ERR_INVALID_RESPONSE;
}

inline void readPeripherals() {
    check(Memory, testMemory());
    // The charger initializes the shared I2C bus before NFC.
    auto error = Tickey.power.begin();
    check(Battery, error == ESP_OK ? powerRead() : error);
    error = Tickey.nfc.begin();
    check(Nfc, error == ESP_OK ? tagRead() : error);
    check(Storage, storageRead(), ESP_ERR_NOT_FOUND);
    check(Panel, Tickey.screen.begin());
}

inline void writeTests() {
    if (report.results[Battery] == Result::Pass)
        check(Charge, chargeLoopback(), ESP_ERR_NOT_SUPPORTED);
    if (report.results[Nfc] == Result::Pass)
        check(TagWrite, tagLoopback(), ESP_ERR_NOT_SUPPORTED);
    if (report.results[Storage] == Result::Pass)
        check(FileWrite, storageLoopback());
}

inline void finish() {
    summaryPage();
    printReport();
}

inline void testSleep() {
    logf("Sleeping for 5 s. The report will appear on wake.");
    report.awaitingWake = wakeMarker;
    const auto error = Tickey.sleepFor(5);
    // Successful deep sleep restarts the chip, so any return is a failure.
    report.awaitingWake = 0;
    check(Wake, error == ESP_OK ? ESP_FAIL : error);
}

inline void run() {
    const bool resuming = report.awaitingWake == wakeMarker;
    if (!resuming) report = {};
    report.awaitingWake = 0;
    tickey::Options options;
    options.screen = options.power = options.nfc = options.storage = false;
    if (!check(Core, Tickey.begin(options))) return printReport();

    if (resuming) {
        record(Wake, esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER
                     ? Result::Pass : Result::Fail);
        const auto error = Tickey.screen.begin();
        if (error != ESP_OK) check(Panel, error);
        return finish();
    }

    readPeripherals();
    displayTests();
    keysPage();
    testKeys();
    extrasPage();
    const auto choice = chooseExtras();
    if (choice == Choice::WriteAndSleep) writeTests();
    if (Tickey.storage.mounted()) check(Unmount, Tickey.storage.end());
    if (choice != Choice::Finish && report.results[Unmount] != Result::Fail) testSleep();
    finish();
}
} // namespace factory
