// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "Tickey.h"

namespace tickey {

esp_err_t Power::begin() {
    Aw32001Charger::Config_t config = {};
    config.sda = GPIO_NUM_41;
    config.scl = GPIO_NUM_42;
    config.int_pin = GPIO_NUM_4;
    return charger_.init(config);
}

} // namespace tickey
