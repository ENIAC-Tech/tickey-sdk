// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once

#include <stdint.h>

namespace ticket::power {

constexpr uint16_t kEmptyBatteryMillivolts = 3300;
constexpr uint16_t kFullBatteryMillivolts = 4000;

constexpr bool isEmpty(uint16_t millivolts) {
    return millivolts <= kEmptyBatteryMillivolts;
}

constexpr bool isFull(uint16_t millivolts) {
    return millivolts > kFullBatteryMillivolts;
}

constexpr uint8_t percentFromMillivolts(uint16_t millivolts) {
    if (millivolts <= kEmptyBatteryMillivolts) {
        return 0;
    }
    if (millivolts >= kFullBatteryMillivolts) {
        return 100;
    }
    return static_cast<uint8_t>(
        ((static_cast<uint32_t>(millivolts) - kEmptyBatteryMillivolts) * 100u) /
        (kFullBatteryMillivolts - kEmptyBatteryMillivolts));
}

} // namespace ticket::power
