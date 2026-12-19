// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "ExternalFlash.h"
#include "NandBackend.h"
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_idf_version.h"
#include "esp_vfs_fat.h"
#include "diskio_impl.h"
#include "nvs.h"

namespace {
constexpr char kPath[] = "/galleryfs";
constexpr uint32_t kCluster = 4096;
tickey::storage_detail::NandBackend backend;
spi_device_handle_t spi = nullptr;
bool busReady = false, ready = false;
uint8_t jedec[3]{};
BYTE drive = FF_DRV_NOT_USED;
char driveName[5]{};
FATFS* fs = nullptr;
// FatFs calls initialize before mount has completed.
DSTATUS diskInit(BYTE) {
    return backend.sectorSize ? 0 : STA_NOINIT;
}

bool validIo(const void* data, DWORD sector, UINT count) {
    if (!data || !count || !backend.sectorSize)
        return false;
    const uint64_t sectors = backend.capacity / backend.sectorSize;
    return sector < sectors && count <= sectors - sector && count <= SIZE_MAX / backend.sectorSize;
}

DRESULT diskRead(BYTE, BYTE* data, DWORD sector, UINT count) {
    if (!validIo(data, sector, count))
        return RES_PARERR;
    return backend.read(data, sector, count) == ESP_OK ? RES_OK : RES_ERROR;
}

DRESULT diskWrite(BYTE, const BYTE* data, DWORD sector, UINT count) {
    if (!validIo(data, sector, count))
        return RES_PARERR;
    return backend.write(data, sector, count) == ESP_OK ? RES_OK : RES_ERROR;
}

DRESULT diskIoctl(BYTE, BYTE command, void* out) {
    if (!backend.sectorSize)
        return RES_NOTRDY;
    if (command == CTRL_SYNC)
        return backend.sync() == ESP_OK ? RES_OK : RES_ERROR;
    if (!out)
        return RES_PARERR;
    switch (command) {
    case GET_SECTOR_COUNT:
        *static_cast<DWORD*>(out) = backend.capacity / backend.sectorSize;
        return RES_OK;
    case GET_SECTOR_SIZE:
        *static_cast<WORD*>(out) = backend.sectorSize;
        return RES_OK;
    case GET_BLOCK_SIZE:
        *static_cast<DWORD*>(out) = 1;
        return RES_OK;
    default:
        return RES_PARERR;
    }
}
// Release in reverse order, including when startup fails after registering FatFs.
void release() {
    if (fs) {
        f_mount(nullptr, driveName, 0);
        esp_vfs_fat_unregister_path(kPath);
        fs = nullptr;
    }
    if (drive != FF_DRV_NOT_USED) {
        ff_diskio_unregister(drive);
        drive = FF_DRV_NOT_USED;
    }
    backend.release();
    if (spi) {
        spi_bus_remove_device(spi);
        spi = nullptr;
    }
    if (busReady) {
        spi_bus_free(SPI3_HOST);
        busReady = false;
    }
    ready = false;
    memset(jedec, 0, sizeof(jedec));
}

esp_err_t claimFormatAttempt() {
    nvs_handle_t nvs;
    auto error = nvs_open("gallery_flash", NVS_READWRITE, &nvs);
    if (error != ESP_OK)
        return error;
    uint8_t formatted = 0;
    error = nvs_get_u8(nvs, "formatted", &formatted);
    if (error != ESP_OK && error != ESP_ERR_NVS_NOT_FOUND) {
        nvs_close(nvs);
        return error;
    }
    if (formatted) {
        nvs_close(nvs);
        return ESP_ERR_INVALID_STATE;
    }
    // Persist intent BEFORE any format. A power cut can never trigger an automatic retry.
    error = nvs_set_u8(nvs, "formatted", 1);
    if (error == ESP_OK)
        error = nvs_commit(nvs);
    nvs_close(nvs);
    if (error != ESP_OK)
        return error;
    return ESP_OK;
}

esp_err_t formatBlankVolume() {
    const auto error = claimFormatAttempt();
    if (error != ESP_OK)
        return error;
    MKFS_PARM options = {};
    options.fmt = FM_ANY | FM_SFD;
    options.n_fat = 2;
    options.au_size = kCluster;
    std::unique_ptr<BYTE[]> work(new (std::nothrow) BYTE[4096]);
    if (!work)
        return ESP_ERR_NO_MEM;
    auto result = f_mkfs(driveName, &options, work.get(), 4096);
    if (result == FR_OK)
        result = f_mount(fs, driveName, 1);
    if (result != FR_OK)
        return ESP_FAIL;
    return backend.sync();
}

esp_err_t mountFat(bool allowFormat) {
    const auto sector = backend.sectorSize;
    if (sector < FF_MIN_SS || sector > FF_MAX_SS || (sector & (sector - 1)) || kCluster % sector ||
        !backend.capacity || backend.capacity % sector || backend.capacity / sector > UINT32_MAX)
        return ESP_ERR_NOT_SUPPORTED;
    auto error = ff_diskio_get_drive(&drive);
    if (error != ESP_OK)
        return error;
    snprintf(driveName, sizeof(driveName), "%u:", drive);
    static const ff_diskio_impl_t io = {diskInit, diskInit, diskRead, diskWrite, diskIoctl};
    ff_diskio_register(drive, &io);
#if ESP_IDF_VERSION_MAJOR >= 6
    const esp_vfs_fat_conf_t config = {kPath, driveName, 8};
    error = esp_vfs_fat_register(&config, &fs);
#else
    error = esp_vfs_fat_register(kPath, driveName, 8, &fs);
#endif
    if (error != ESP_OK)
        return error;
    FRESULT result = f_mount(fs, driveName, 1);
    // An ordinary mount is read-only with respect to provisioning metadata.
    if (result == FR_OK)
        return uint32_t(fs->csize) * sector == kCluster ? ESP_OK : ESP_ERR_NOT_SUPPORTED;
    if (result != FR_NO_FILESYSTEM || !allowFormat)
        return ESP_FAIL;
    return formatBlankVolume();
}

esp_err_t configureSpi() {
    gpio_config_t pins = {};
    pins.pin_bit_mask = (1ULL << 9) | (1ULL << 14);
    pins.mode = GPIO_MODE_OUTPUT;
    auto error = gpio_config(&pins);
    if (error != ESP_OK)
        return error;
    error = gpio_set_level(GPIO_NUM_9, 1);
    if (error != ESP_OK)
        return error;
    error = gpio_set_level(GPIO_NUM_14, 1);
    if (error != ESP_OK)
        return error;
    spi_bus_config_t bus = {};
    bus.mosi_io_num = 11;
    bus.miso_io_num = 13;
    bus.sclk_io_num = 12;
    bus.quadhd_io_num = bus.quadwp_io_num = -1;
    bus.max_transfer_sz = 4096;
    error = spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO);
    if (error != ESP_OK)
        return error;
    busReady = true;
    error = gpio_set_pull_mode(GPIO_NUM_13, GPIO_PULLUP_ONLY);
    if (error != ESP_OK)
        return error;
    spi_device_interface_config_t dev = {};
    dev.clock_speed_hz = 32000000;
    dev.spics_io_num = 10;
    dev.queue_size = 4;
    dev.flags = SPI_DEVICE_HALFDUPLEX;
    error = spi_bus_add_device(SPI3_HOST, &dev, &spi);
    if (error != ESP_OK)
        return error;
    return ESP_OK;
}

esp_err_t readJedec(uint8_t (&result)[3]) {
    spi_transaction_ext_t id = {};
    id.base.flags = SPI_TRANS_VARIABLE_CMD | SPI_TRANS_VARIABLE_ADDR | SPI_TRANS_USE_RXDATA;
    id.command_bits = 8;
    id.address_bits = 8;
    id.base.cmd = 0x9f;
    id.base.rxlength = 24;
    const auto error = spi_device_transmit(spi, &id.base);
    if (error == ESP_OK)
        memcpy(result, id.base.rx_data, sizeof(result));
    return error;
}

esp_err_t identifyNand() {
    auto error = readJedec(jedec);
    if (error != ESP_OK)
        return error;
    if (jedec[0] == 0xff || jedec[0] == 0)
        return ESP_ERR_NOT_FOUND;
    if (jedec[1] != 0xff || jedec[2] != 0xff)
        return ESP_OK;

    // An undriven MISO can take several clock cycles to rise under the weak pull-up.
    error = gpio_set_pull_mode(GPIO_NUM_13, GPIO_PULLDOWN_ONLY);
    if (error != ESP_OK)
        return error;
    uint8_t pulledDown[3]{};
    error = readJedec(pulledDown);
    const auto restoreError = gpio_set_pull_mode(GPIO_NUM_13, GPIO_PULLUP_ONLY);
    if (error != ESP_OK)
        return error;
    if (restoreError != ESP_OK)
        return restoreError;
    return (pulledDown[0] | pulledDown[1] | pulledDown[2]) == 0 ? ESP_ERR_NOT_FOUND : ESP_OK;
}

esp_err_t probe(bool allowFormat) {
    auto error = configureSpi();
    if (error != ESP_OK)
        return error;
    error = identifyNand();
    if (error != ESP_OK)
        return error;
    spi_nand_flash_config_t config = {};
    config.device_handle = spi;
    config.gc_factor = 45;
    config.io_mode = SPI_NAND_IO_MODE_SIO;
    config.flags = SPI_DEVICE_HALFDUPLEX;
    error = backend.begin(config);
    // A responding but unrecognized chip is not an absent device.
    if (error == ESP_ERR_NOT_FOUND)
        return ESP_ERR_NOT_SUPPORTED;
    return error == ESP_OK ? mountFat(allowFormat) : error;
}
} // namespace
namespace tickey {
esp_err_t ExternalFlash::begin(const Options& options) {
    if (ready)
        return ESP_OK;
    auto error = probe(options.formatIfEmpty);
    if (error == ESP_OK)
        ready = true;
    else
        release();
    return error;
}

bool ExternalFlash::mounted() const {
    return ready;
}

esp_err_t ExternalFlash::info(Info& out) const {
    out = {};
    if (!ready)
        return ESP_ERR_INVALID_STATE;
    out.capacityBytes = backend.capacity;
    out.sectorBytes = backend.sectorSize;
    memcpy(out.jedec, jedec, 3);
    return ESP_OK;
}

esp_err_t ExternalFlash::sync() {
    return ready ? backend.sync() : ESP_ERR_INVALID_STATE;
}

esp_err_t ExternalFlash::end() {
    if (!ready)
        return ESP_OK;
    auto error = backend.sync();
    if (error != ESP_OK)
        return error;
    release();
    return ESP_OK;
}
} // namespace tickey
