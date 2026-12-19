// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once
#include "esp_idf_version.h"
#include "sdkconfig.h"
#if !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "TICKEY requires an ESP32-S3 board"
#endif
#if ESP_IDF_VERSION_MAJOR != 5 || ESP_IDF_VERSION_MINOR != 4
#error "TICKEY requires an IDF 5.4 based core (Arduino ESP32 3.2.1)"
#endif
#if CONFIG_FREERTOS_HZ != 1000
#error "TICKEY panel binary requires CONFIG_FREERTOS_HZ=1000"
#endif
