// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

class NdefUriBuilder {
public:
    /// Encode one short URI record. The https:// prefix occupies one byte,
    /// leaving up to 254 bytes for the remainder of the URL.
    static esp_err_t buildHttpsUriRecord(const char* absolute_url, uint8_t* out, size_t out_cap,
                                         size_t* out_len);
};
