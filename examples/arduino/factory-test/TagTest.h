// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once

#include <Tickey.h>
#include <algorithm>
#include <cstring>

#include "Report.h"

namespace factory {

inline esp_err_t tagRead() {
    uint8_t uid[8] = {};
    auto error = Tickey.nfc.uid(uid);
    if (error != ESP_OK) {
        return error;
    }
    if (std::all_of(uid, uid + sizeof(uid), [](uint8_t byte) { return byte == 0; }) ||
        std::all_of(uid, uid + sizeof(uid), [](uint8_t byte) { return byte == 0xff; })) {
        logf("NFC UID is invalid");
        return ESP_ERR_INVALID_RESPONSE;
    }

    uint8_t data[St25DvDriver::kUserMemoryBytes];
    size_t length = 0;
    error = Tickey.nfc.read(data, sizeof(data), &length);
    if (error == ESP_ERR_NOT_FOUND) {
        logf("NFC UID read, no supported CC/NDEF layout (blank or unformatted)");
        return ESP_OK;
    }
    if (error == ESP_OK) {
        logf("NFC UID read, formatted NDEF size %u bytes", static_cast<unsigned>(length));
    }
    return error;
}

inline esp_err_t tagLoopback() {
    // One short NDEF URI record with HTTPS prefix code 0x04.
    constexpr char url[] = "https://www.eniacelec.com/products/tickey";
    constexpr size_t prefixLength = sizeof("https://") - 1;
    constexpr size_t suffixLength = sizeof(url) - 1 - prefixLength;
    constexpr uint8_t header[] = {0xd1, 0x01, suffixLength + 1, 'U', 0x04};

    uint8_t data[St25DvDriver::kUserMemoryBytes];
    size_t length = 0;
    auto result = Tickey.nfc.read(data, sizeof(data), &length);
    if (result == ESP_ERR_NOT_FOUND || (result == ESP_OK && length != 0)) {
        logf("NFC write check requires a formatted empty NDEF message");
        return ESP_ERR_NOT_SUPPORTED;
    }
    if (result != ESP_OK) {
        return result;
    }

    result = Tickey.nfc.setUrl(url);
    if (result == ESP_OK) {
        result = Tickey.nfc.read(data, sizeof(data), &length);
    }
    if (result == ESP_OK &&
        (length != sizeof(header) + suffixLength ||
         std::memcmp(data, header, sizeof(header)) != 0 ||
         std::memcmp(data + sizeof(header), url + prefixLength, suffixLength) != 0)) {
        result = ESP_ERR_INVALID_RESPONSE;
    }

    // A failed write may have reached the tag before returning an error.
    const auto cleared = Tickey.nfc.clear();
    const auto verified = Tickey.nfc.read(data, sizeof(data), &length);
    if (cleared != ESP_OK || verified != ESP_OK || length != 0) {
        logf("NFC cleanup failed (loopback %s, clear %s, read %s, size %u)",
             esp_err_to_name(result), esp_err_to_name(cleared), esp_err_to_name(verified),
             static_cast<unsigned>(length));
        if (cleared != ESP_OK) {
            return cleared;
        }
        return verified != ESP_OK ? verified : ESP_ERR_INVALID_RESPONSE;
    }
    logf("NFC empty NDEF restored");
    return result;
}

} // namespace factory
