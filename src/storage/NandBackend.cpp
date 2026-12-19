// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "NandBackend.h"
namespace tickey::storage_detail {
esp_err_t NandBackend::begin(spi_nand_flash_config_t& config) {
#ifdef CONFIG_NAND_FLASH_ENABLE_BDL
    auto error = nand_flash_get_blockdev(&config, &raw_);
    if (error != ESP_OK)
        return error;
    error = spi_nand_flash_wl_get_blockdev(raw_, &wl_);
    if (error != ESP_OK)
        return error;
    if (wl_->geometry.read_size != wl_->geometry.write_size)
        return ESP_ERR_NOT_SUPPORTED;
    sectorSize = wl_->geometry.read_size;
    capacity = wl_->geometry.disk_size;
    return ESP_OK;
#else
    auto error = spi_nand_flash_init_device(&config, &device_);
    if (error != ESP_OK)
        return error;
    error = spi_nand_flash_get_sector_size(device_, &sectorSize);
    if (error != ESP_OK)
        return error;
    uint32_t sectors = 0;
    error = spi_nand_flash_get_capacity(device_, &sectors);
    capacity = uint64_t(sectors) * sectorSize;
    return error;
#endif
}

esp_err_t NandBackend::read(uint8_t* data, uint32_t sector, uint32_t count) {
#ifdef CONFIG_NAND_FLASH_ENABLE_BDL
    // The block-device API uses byte offsets. The legacy driver below uses sectors.
    const size_t bytes = size_t(count) * sectorSize;
    return wl_->ops->read(wl_, data, bytes, uint64_t(sector) * sectorSize, bytes);
#else
    for (uint32_t i = 0; i < count; ++i) {
        auto error = spi_nand_flash_read_sector(device_, data + size_t(i) * sectorSize, sector + i);
        if (error != ESP_OK)
            return error;
    }
    return ESP_OK;
#endif
}

esp_err_t NandBackend::write(const uint8_t* data, uint32_t sector, uint32_t count) {
#ifdef CONFIG_NAND_FLASH_ENABLE_BDL
    return wl_->ops->write(wl_, data, uint64_t(sector) * sectorSize, size_t(count) * sectorSize);
#else
    for (uint32_t i = 0; i < count; ++i) {
        auto error =
            spi_nand_flash_write_sector(device_, data + size_t(i) * sectorSize, sector + i);
        if (error != ESP_OK)
            return error;
    }
    return ESP_OK;
#endif
}

esp_err_t NandBackend::sync() {
#ifdef CONFIG_NAND_FLASH_ENABLE_BDL
    return wl_->ops->sync(wl_);
#else
    return spi_nand_flash_sync(device_);
#endif
}

void NandBackend::release() {
#ifdef CONFIG_NAND_FLASH_ENABLE_BDL
    // Releasing the wear-leveling device also releases its underlying raw device.
    if (wl_) {
        wl_->ops->release(wl_);
        wl_ = nullptr;
        raw_ = nullptr;
    } else if (raw_) {
        raw_->ops->release(raw_);
        raw_ = nullptr;
    }
#else
    if (device_) {
        spi_nand_flash_deinit_device(device_);
        device_ = nullptr;
    }
#endif
    sectorSize = 0;
    capacity = 0;
}
} // namespace tickey::storage_detail
