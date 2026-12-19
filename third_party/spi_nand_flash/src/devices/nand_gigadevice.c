/*
 * SPDX-FileCopyrightText: 2015-2024 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Modified by ENIAC TECHNOLOGY LIMITED for TICKEY.
 * Added extended ID detection and device support.
 */

#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include "esp_check.h"
#include "nand.h"
#include "spi_nand_oper.h"
#include "nand_flash_devices.h"

static const char *TAG = "nand_gigadevice";

esp_err_t spi_nand_gigadevice_init(spi_nand_flash_device_t *dev)
{
    esp_err_t ret = ESP_OK;
    uint8_t device_id = 0;
    uint8_t raw_id[3] = {0};
    uint16_t extended_device_id = 0;

    ESP_RETURN_ON_ERROR(spi_nand_read_device_id(dev, &device_id, sizeof(device_id)), TAG, "%s, Failed to get the device ID %d", __func__, ret);
    ret = spi_nand_read_id_raw(dev, 1, raw_id, sizeof(raw_id));
    if (ret == ESP_OK && raw_id[2] == SPI_NAND_FLASH_GIGADEVICE_MI) {
        extended_device_id = ((uint16_t)raw_id[0] << 8) | raw_id[1];
        dev->device_info.manufacturer_id = raw_id[2];
        dev->device_info.device_id = extended_device_id;
        snprintf(dev->device_info.chip_name, sizeof(dev->device_info.chip_name),
                 "gigadevice-0x%04" PRIx16, extended_device_id);
        ESP_LOGD(TAG, "%s: raw_id=%02x %02x %02x extended_device_id=%04x", __func__,
                 raw_id[0], raw_id[1], raw_id[2], extended_device_id);
    } else {
        dev->device_info.device_id = device_id;
        snprintf(dev->device_info.chip_name, sizeof(dev->device_info.chip_name),
                 "gigadevice-0x%02" PRIx8, device_id);
        ESP_LOGD(TAG, "%s: device_id: %x\n", __func__, device_id);
    }

    dev->chip.has_quad_enable_bit = 1;
    dev->chip.quad_enable_bit_pos = 0;
    dev->chip.read_page_delay_us = 25;
    dev->chip.erase_block_delay_us = 3200;
    dev->chip.program_page_delay_us = 380;
    if (extended_device_id == GIGADEVICE_DI_B148) {
        dev->chip.ecc_data.ecc_status_reg_len_in_bits = 3;
        dev->chip.num_blocks = 1024;
        dev->chip.flags |= NAND_FLAG_CACHE_READ_ADDR3;
        return ESP_OK;
    }
    switch (device_id) {
    case GIGADEVICE_DI_51:
    case GIGADEVICE_DI_41:
    case GIGADEVICE_DI_31:
    case GIGADEVICE_DI_21:
    case GIGADEVICE_DI_81:
    case GIGADEVICE_DI_91:
        dev->chip.num_blocks = 1024;
        break;
    case GIGADEVICE_DI_52:
    case GIGADEVICE_DI_42:
    case GIGADEVICE_DI_32:
    case GIGADEVICE_DI_22:
    case GIGADEVICE_DI_92:
    case GIGADEVICE_DI_82:
        dev->chip.num_blocks = 2048;
        break;
    case GIGADEVICE_DI_55:
    case GIGADEVICE_DI_45:
    case GIGADEVICE_DI_35:
    case GIGADEVICE_DI_25:
        dev->chip.num_blocks = 4096;
        break;
    case GIGADEVICE_DI_95:
    case GIGADEVICE_DI_85:
        dev->chip.num_blocks = 4096;
        dev->chip.flags = NAND_FLAG_HAS_PROG_PLANE_SELECT | NAND_FLAG_HAS_READ_PLANE_SELECT;
        dev->chip.num_planes = 2;
        break;
    default:
        return ESP_ERR_INVALID_RESPONSE;
    }
    return ESP_OK;
}
