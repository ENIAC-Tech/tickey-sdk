// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once

#include "esp_err.h"

namespace tickey::detail {

/** Loads the persistent fault latch before any optional device initialization. */
esp_err_t initializeFaultState();

/** Reports whether panel operation is blocked. */
bool faultActive();

/** Latches the fault and parks the board in deep sleep with no wake source. */
[[noreturn]] void parkFault();

} // namespace tickey::detail
