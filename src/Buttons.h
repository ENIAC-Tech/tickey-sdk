// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once

#include <stdint.h>
#include "esp_err.h"

namespace tickey {

enum class Key : uint8_t { Back, Up, Down };

/** Polls the three board keys and debounces transitions. */
class Buttons {
public:
    /**
     * Configures and samples the key inputs. A key already down at startup has
     * no press edge. Returns the first GPIO configuration error.
     */
    esp_err_t begin();

    /** Polls all keys and replaces the edge flags for the current update. */
    void update();

    /** Reports a debounced press on the most recent update. */
    bool pressed(Key key) const;

    /** Reports a debounced release on the most recent update. */
    bool released(Key key) const;

    /** Reports the current debounced state. */
    bool down(Key key) const;

    /** Returns milliseconds since the accepted press, or zero when released. */
    uint32_t heldMs(Key key) const;

private:
    struct State {
        bool raw = false;
        bool stable = false;
        bool press = false;
        bool release = false;
        int64_t changed = 0;
        int64_t since = 0;
    };

    State states_[3];
};

} // namespace tickey
