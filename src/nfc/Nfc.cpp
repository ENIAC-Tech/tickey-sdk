// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "Tickey.h"

#include "nfc/NdefUriBuilder.h"

namespace tickey {

esp_err_t Nfc::begin() {
    St25DvDriver::Config_t config = {};
    config.port = I2C_NUM_0;
    config.sda = GPIO_NUM_41;
    config.scl = GPIO_NUM_42;
    config.gpo = GPIO_NUM_3;
    config.frequency_hz = 400000;
    config.timeout_ms = 100;
    return driver_.init(config);
}

esp_err_t Nfc::setUrl(const char* url) {
    uint8_t data[St25DvDriver::kMaxNdefBytes];
    size_t size = 0;
    const auto error = NdefUriBuilder::buildHttpsUriRecord(url, data, sizeof(data), &size);
    if (error != ESP_OK) {
        return error;
    }
    return driver_.writeNdef(data, size);
}

} // namespace tickey
