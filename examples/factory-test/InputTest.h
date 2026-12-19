// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once
#include "Report.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace factory {
using tickey::Key;
constexpr Key keys[] = {Key::Back, Key::Up, Key::Down};
constexpr Item keyItems[] = {BackKey, UpKey, DownKey};

inline void poll() {
    vTaskDelay(pdMS_TO_TICKS(5) + 1);
    Tickey.update();
}

// Ignore keys already held when a new screen appears, including during refresh.
inline bool releasedAll() {
    for (int i = 0; i < 8; ++i) poll();
    for (Key key : keys) {
        if (Tickey.buttons.down(key)) return false;
    }
    return true;
}

inline Result inspectImage() {
    logf("Inspect image. UP pass, DOWN fail, BACK skip (60 s).");
    const auto deadline = esp_timer_get_time() + 60000000LL;
    while (esp_timer_get_time() < deadline && !releasedAll()) {}
    while (esp_timer_get_time() < deadline) {
        poll();
        if (Tickey.buttons.pressed(Key::Up)) return Result::Pass;
        if (Tickey.buttons.pressed(Key::Down)) return Result::Fail;
        if (Tickey.buttons.pressed(Key::Back)) break;
    }
    return Result::Skip;
}

inline void testKeys() {
    logf("Press and release BACK, UP and DOWN in any order (45 s).");
    bool started[3] = {};
    uint32_t held[3] = {};
    int remaining = 3;
    const auto deadline = esp_timer_get_time() + 45000000LL;
    while (remaining && esp_timer_get_time() < deadline) {
        poll();
        for (int i = 0; i < 3; ++i) {
            if (report.results[keyItems[i]] == Result::Pass) continue;
            if (Tickey.buttons.pressed(keys[i])) started[i] = true;
            if (Tickey.buttons.down(keys[i])) held[i] = Tickey.buttons.heldMs(keys[i]);
            if (!started[i] || !Tickey.buttons.released(keys[i])) continue;
            logf("%s held %lu ms", labels[keyItems[i]], (unsigned long)held[i]);
            record(keyItems[i], Result::Pass);
            --remaining;
        }
    }
    for (Item item : keyItems) {
        if (report.results[item] != Result::Pass) record(item, Result::Fail);
    }
}

enum class Choice { Finish, Sleep, WriteAndSleep };

inline Choice chooseExtras() {
    logf("Hold UP 2 s for temporary NFC/NAND writes, charger toggle and timer sleep.");
    logf("DOWN tests only sleep. BACK or timeout finishes without writes (45 s).");
    const auto deadline = esp_timer_get_time() + 45000000LL;
    while (esp_timer_get_time() < deadline && !releasedAll()) {}
    bool armed = false;
    while (esp_timer_get_time() < deadline) {
        poll();
        if (Tickey.buttons.pressed(Key::Back)) break;
        if (Tickey.buttons.pressed(Key::Down)) return Choice::Sleep;
        if (Tickey.buttons.pressed(Key::Up)) armed = true;
        if (armed && Tickey.buttons.heldMs(Key::Up) >= 2000) return Choice::WriteAndSleep;
    }
    return Choice::Finish;
}
} // namespace factory
