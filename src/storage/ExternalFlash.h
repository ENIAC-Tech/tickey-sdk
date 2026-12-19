// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once
#include <cstdint>
#include "esp_err.h"

namespace tickey {
// One board-owned SPI3 NAND volume. Lifecycle calls belong to one task;
// close all FILE/Arduino streams before end() or Device::sleepFor().
class ExternalFlash {
public:
    /// Only opt into formatting for a known blank volume. A damaged volume can look blank.
    struct Options {
        bool formatIfEmpty = false;
    };
    struct Info {
        uint64_t capacityBytes = 0;
        uint32_t sectorBytes = 0;
        uint8_t jedec[3]{};
    };
    /// Mount without formatting. An absent NAND returns ESP_ERR_NOT_FOUND.
    esp_err_t begin() { return begin(Options{}); }
    esp_err_t begin(const Options& options);
    bool mounted() const;
    const char* basePath() const { return "/galleryfs"; }
    /// Returns usable capacity and the three JEDEC identification bytes while mounted.
    esp_err_t info(Info& out) const;
    // Flush application streams first. Sync commits the wear-leveling journal.
    esp_err_t sync();
    // On sync failure keep the volume mounted and return the error.
    esp_err_t end();
};
} // namespace tickey
