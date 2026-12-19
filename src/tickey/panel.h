/* SPDX-License-Identifier: LicenseRef-TICKEY-SDK
 * Public ABI only. The implementation is separately licensed proprietary code.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#ifdef __cplusplus
extern "C" {
#endif
#define TICKEY_PANEL_ABI_VERSION 1u
typedef struct tickey_panel* tickey_panel_handle;
typedef enum {
    TICKEY_MONO = 0,
    TICKEY_COLOR_FAST = 1,
    TICKEY_COLOR_QUALITY = 2
} tickey_pixel_format;
typedef struct {
    uint32_t abi_version;
    size_t struct_size;
    uint32_t idf_major_minor;
    uint32_t rtos_tick_hz;
    size_t static_semaphore_size;
    /* Must remain valid for the lifetime of the driver. */
    bool (*fault_active)(void);
    /* Must persist the fatal state, disable wakes, hold reset low and never return. */
    void (*fault_park)(void);
} tickey_panel_config;
/* One physical panel per process. Only TICKEY pin mapping is supported. */
esp_err_t tickey_panel_create(const tickey_panel_config*, tickey_panel_handle*);
esp_err_t tickey_panel_begin(tickey_panel_handle);
/* Controller-native 720x480 row-major: mono MSB-first (43200 bytes),
 * color palette indexes (345600 bytes). Synchronous; input remains caller-owned. */
esp_err_t tickey_panel_present(tickey_panel_handle, const uint8_t*, size_t, tickey_pixel_format);
esp_err_t tickey_panel_wait(tickey_panel_handle);
esp_err_t tickey_panel_sleep(tickey_panel_handle);
esp_err_t tickey_panel_destroy(tickey_panel_handle);
#ifdef __cplusplus
}
#endif
