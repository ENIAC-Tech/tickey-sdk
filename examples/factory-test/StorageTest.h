// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once

#include <Tickey.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

#include "Report.h"

namespace factory {

inline esp_err_t storageRead() {
    const auto mounted = Tickey.storage.begin();
    if (mounted != ESP_OK) {
        return mounted;
    }
    if (!Tickey.storage.mounted()) {
        return ESP_ERR_INVALID_STATE;
    }

    tickey::ExternalFlash::Info info;
    const auto error = Tickey.storage.info(info);
    if (error == ESP_OK) {
        logf("Storage mounted at %s, capacity %llu bytes, sector %lu bytes, JEDEC %02X %02X %02X",
             Tickey.storage.basePath(), static_cast<unsigned long long>(info.capacityBytes),
             static_cast<unsigned long>(info.sectorBytes), static_cast<unsigned>(info.jedec[0]),
             static_cast<unsigned>(info.jedec[1]), static_cast<unsigned>(info.jedec[2]));
    }
    return error;
}

inline esp_err_t verifyStorageFile(const char* path, const char* expected, size_t length) {
    const int file = open(path, O_RDONLY);
    if (file < 0) {
        logf("Storage test file reopen failed (errno %d)", errno);
        return ESP_FAIL;
    }

    char actual[64];
    const auto count = read(file, actual, sizeof(actual));
    const int closed = close(file);
    if (count < 0 || closed != 0) {
        logf("Storage test file read or close failed");
        return ESP_FAIL;
    }
    return static_cast<size_t>(count) == length && std::memcmp(expected, actual, length) == 0
               ? ESP_OK : ESP_ERR_INVALID_RESPONSE;
}

inline esp_err_t storageLoopback() {
    if (!Tickey.storage.mounted()) {
        return ESP_ERR_INVALID_STATE;
    }
    char path[64];
    const int chars = std::snprintf(path, sizeof(path), "%s/TKFTEST.TMP", Tickey.storage.basePath());
    if (chars < 0 || static_cast<size_t>(chars) >= sizeof(path)) {
        return ESP_ERR_INVALID_SIZE;
    }

    const int file = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (file < 0) {
        const int error = errno;
        logf("Storage test file creation failed for %s (errno %d)", path, error);
        return error == EEXIST ? ESP_ERR_INVALID_STATE : ESP_FAIL;
    }

    constexpr char payload[] = "TICKEY factory storage test\n";
    constexpr size_t length = sizeof(payload) - 1;
    const bool written = write(file, payload, length) == static_cast<ssize_t>(length);
    const int flushed = fsync(file);
    const int closed = close(file);
    auto result = written && flushed == 0 && closed == 0 ? Tickey.storage.sync() : ESP_FAIL;
    if (result == ESP_OK) {
        result = verifyStorageFile(path, payload, length);
    }

    const int removed = unlink(path);
    const int removeError = errno;
    const auto synced = Tickey.storage.sync();
    if (removed != 0 || synced != ESP_OK) {
        logf("Storage cleanup failed for %s (loopback %s, remove errno %d, sync %s)",
             path, esp_err_to_name(result), removed == 0 ? 0 : removeError, esp_err_to_name(synced));
        return removed == 0 ? synced : ESP_FAIL;
    }
    logf("Storage test file removed and volume synchronized");
    return result;
}

} // namespace factory
