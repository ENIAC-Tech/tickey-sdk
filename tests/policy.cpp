// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "power/BatteryPolicy.h"
#include "ui/SpectraPalette.h"

using ticket::power::percentFromMillivolts;
static_assert(percentFromMillivolts(3200) == 0);
static_assert(percentFromMillivolts(3300) == 0);
static_assert(percentFromMillivolts(3650) == 50);
static_assert(percentFromMillivolts(3999) == 99);
static_assert(percentFromMillivolts(4000) == 100);
static_assert(percentFromMillivolts(4200) == 100);

int main() {
    using Kind = Ui::SpectraPaletteKind;
    const auto* fast = Ui::spectraRemapLut(Kind::ColorQual, Kind::ColorFast);
    const auto* identity = Ui::spectraRemapLut(Kind::ColorQual, Kind::ColorQual);
    if (fast[Ui::spectraWhiteIndex(Kind::ColorQual)] != Ui::spectraWhiteIndex(Kind::ColorFast)) {
        return 1;
    }
    for (int index = 0; index < 256; ++index) {
        if (identity[index] != index) {
            return 2;
        }
    }
    return 0;
}
