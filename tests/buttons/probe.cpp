// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "Buttons.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include <cstdio>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "Failed: %s\n", #condition);                                      \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

int main() {
    using tickey::Key;
    tickey::Buttons buttons;
    level[0] = 0; // Back held at boot is down without generating a new press.
    CHECK(buttons.begin() == ESP_OK);
    CHECK(buttons.down(Key::Back) && !buttons.pressed(Key::Back));

    level[0] = 1;
    level[1] = 1;
    buttons.update();
    nowUs = 24999;
    buttons.update();
    CHECK(!buttons.down(Key::Up) && buttons.down(Key::Back));

    nowUs = 25000;
    buttons.update();
    CHECK(buttons.pressed(Key::Up) && buttons.released(Key::Back));
    CHECK(buttons.heldMs(Key::Up) == 0);
    nowUs += 1500000;
    buttons.update();
    CHECK(!buttons.pressed(Key::Up) && !buttons.released(Key::Back));
    CHECK(buttons.heldMs(Key::Up) == 1500);

    // A transient low level must not interrupt a held key.
    level[1] = 0;
    buttons.update();
    nowUs += 5000;
    level[1] = 1;
    buttons.update();
    CHECK(buttons.down(Key::Up) && !buttons.released(Key::Up));
    CHECK(!buttons.down(static_cast<Key>(255)));
    return 0;
}
