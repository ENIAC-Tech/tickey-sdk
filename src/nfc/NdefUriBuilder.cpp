// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "NdefUriBuilder.h"

#include <string.h>

esp_err_t NdefUriBuilder::buildHttpsUriRecord(const char* absolute_url, uint8_t* out,
                                              size_t out_cap, size_t* out_len) {
    if (absolute_url == nullptr || out == nullptr || out_len == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    static constexpr const char* kPrefix = "https://";
    static constexpr uint8_t kUriPrefixCode = 0x04;
    const size_t prefix_len = strlen(kPrefix);
    if (strncmp(absolute_url, kPrefix, prefix_len) != 0) {
        return ESP_ERR_INVALID_ARG;
    }
    const char* remainder = absolute_url + prefix_len;
    const size_t remainder_len = strlen(remainder);
    const size_t payload_len = 1u + remainder_len;
    const size_t record_len = 4u + payload_len;
    if (payload_len > 0xFFu || record_len > out_cap) {
        return ESP_ERR_INVALID_SIZE;
    }

    out[0] = 0xD1; /* MB + ME + SR + TNF well-known */
    out[1] = 0x01; /* type length */
    out[2] = static_cast<uint8_t>(payload_len);
    out[3] = 0x55; /* 'U' URI record */
    out[4] = kUriPrefixCode;
    memcpy(out + 5, remainder, remainder_len);
    *out_len = record_len;
    return ESP_OK;
}
