// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once
#include "spi_nand_flash.h"
#include "sdkconfig.h"
#ifdef CONFIG_NAND_FLASH_ENABLE_BDL
#include "esp_nand_blockdev.h"
#endif

namespace tickey::storage_detail {
class NandBackend {
public:
    uint32_t sectorSize = 0;
    uint64_t capacity = 0;
    esp_err_t begin(spi_nand_flash_config_t& config);
    esp_err_t read(uint8_t* data, uint32_t sector, uint32_t count);
    esp_err_t write(const uint8_t* data, uint32_t sector, uint32_t count);
    esp_err_t sync();
    void release();

private:
#ifdef CONFIG_NAND_FLASH_ENABLE_BDL
    esp_blockdev_handle_t raw_ = nullptr, wl_ = nullptr;
#else
    spi_nand_flash_device_t* device_ = nullptr;
#endif
};
} // namespace tickey::storage_detail
