// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once
#include <Tickey.h>
#include <cstdarg>
#include <cstdio>
#include "esp_attr.h"
#include "esp_sleep.h"

namespace factory {

inline void logf(const char* format, ...) {
    char line[200];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
#ifdef ARDUINO
    Serial.println(line);
#else
    puts(line);
    fflush(stdout);
#endif
}

enum Item : uint8_t {
    Core, Memory, Battery, Nfc, Storage, Panel, Quality, Fast, Typeface,
    BackKey, UpKey, DownKey, Charge, TagWrite, FileWrite, Unmount, Wake, Count
};
enum class Result : uint8_t { Skip, Pass, Fail };

constexpr const char* labels[] = {
    "Startup", "PSRAM", "Battery", "NFC read", "NAND", "Panel", "Quality", "Fast",
    "TTF", "Back", "Up", "Down", "Charge", "NFC write", "File R/W", "Unmount", "Wake"
};
static_assert(sizeof(labels) / sizeof(*labels) == Count, "Each check needs a label");

struct Report {
    Result results[Count];
    uint32_t awaitingWake;
};

// Store only scalar results. The display and peripheral handles are rebuilt after wake.
static RTC_DATA_ATTR Report report = {};
constexpr uint32_t wakeMarker = 0x544B4654;

inline const char* text(Result r) {
    return r == Result::Pass ? "PASS" : r == Result::Fail ? "FAIL" : "SKIP";
}

inline void record(Item item, Result result) {
    report.results[item] = result;
    logf("[%s] %s", text(result), labels[item]);
}

inline bool check(Item item, esp_err_t error, esp_err_t skip = ESP_OK) {
    if (error != ESP_OK) logf("%s %s", labels[item], esp_err_to_name(error));
    record(item, error == ESP_OK ? Result::Pass :
                 error == skip ? Result::Skip : Result::Fail);
    return error == ESP_OK;
}

inline const char* verdict() {
    bool skipped = false;
    for (auto result : report.results) {
        if (result == Result::Fail) return "FAIL";
        if (result == Result::Skip) skipped = true;
    }
    return skipped ? "PARTIAL" : "PASS";
}

inline void printReport() {
    logf("\nTICKEY factory-test");
    for (int i = 0; i < Count; ++i) logf("%-10s %s", labels[i], text(report.results[i]));
    logf("RESULT %s", verdict());
}
} // namespace factory
