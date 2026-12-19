#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <map>
#include <string>
using esp_err_t = int;
constexpr int ESP_OK = 0, ESP_FAIL = -1, ESP_ERR_INVALID_STATE = 1, ESP_ERR_NOT_FOUND = 2,
              ESP_ERR_NVS_NOT_FOUND = 3, ESP_ERR_NO_MEM = 4, ESP_ERR_NOT_SUPPORTED = 5,
              ESP_ERR_INVALID_ARG = 6, ESP_ERR_INVALID_RESPONSE = 7;
constexpr int GPIO_NUM_9 = 9, GPIO_NUM_14 = 14, GPIO_NUM_13 = 13;
inline const char* esp_err_to_name(int) {
    return "fake";
}
#define ESP_LOGE(...) ((void)0)
inline std::string scenario;
inline std::map<std::string, uint8_t> flags;
inline int probes = 0, nandProbes = 0, formats = 0, frees = 0, syncs = 0;
inline bool fatExists = false;
inline int releases = 0;
using nvs_handle_t = int;
constexpr int NVS_READWRITE = 1;
inline int nvs_open(const char*, int, int* out) {
    *out = 1;
    return 0;
}
inline void nvs_close(int) {
}
inline int nvs_get_u8(int, const char* key, uint8_t* out) {
    if (scenario == "nvs-read-error")
        return ESP_FAIL;
    auto it = flags.find(key);
    if (it == flags.end())
        return ESP_ERR_NVS_NOT_FOUND;
    *out = it->second;
    return 0;
}
inline int nvs_set_u8(int, const char* key, uint8_t value) {
    flags[key] = value;
    return 0;
}
inline int nvs_commit(int) {
    return scenario == "nvs-write-error" ? ESP_FAIL : ESP_OK;
}
using gpio_num_t = int;
constexpr int GPIO_MODE_OUTPUT = 1, GPIO_PULLUP_ONLY = 1, GPIO_PULLDOWN_ONLY = 2;
inline int misoPull = GPIO_PULLUP_ONLY;
struct gpio_config_t {
    uint64_t pin_bit_mask;
    int mode;
};
inline int gpio_config(const gpio_config_t*) {
    return 0;
}
inline int gpio_set_level(int, int) {
    return 0;
}
inline int gpio_set_pull_mode(int pin, int mode) {
    if (pin == GPIO_NUM_13) {
        if (scenario == "pull-restore-error" && misoPull == GPIO_PULLDOWN_ONLY)
            return ESP_ERR_INVALID_STATE;
        misoPull = mode;
    }
    return 0;
}
constexpr int SPI3_HOST = 3, SPI_DMA_CH_AUTO = 1, SPI_DEVICE_HALFDUPLEX = 1,
              SPI_TRANS_VARIABLE_CMD = 2, SPI_TRANS_VARIABLE_ADDR = 4, SPI_TRANS_USE_RXDATA = 8;
using spi_device_handle_t = void*;
struct spi_bus_config_t {
    int mosi_io_num, miso_io_num, sclk_io_num, quadhd_io_num, quadwp_io_num, max_transfer_sz;
};
struct spi_device_interface_config_t {
    int clock_speed_hz, spics_io_num, queue_size, flags;
};
struct spi_transaction_t {
    int flags, cmd, rxlength;
    uint8_t rx_data[4];
};
struct spi_transaction_ext_t {
    spi_transaction_t base;
    int command_bits, address_bits;
};
inline int spi_bus_initialize(int, const spi_bus_config_t*, int) {
    return 0;
}
inline int spi_bus_free(int) {
    ++frees;
    return 0;
}
inline int spi_bus_add_device(int, const spi_device_interface_config_t*, void** out) {
    *out = (void*)1;
    return 0;
}
inline int spi_bus_remove_device(void*) {
    return 0;
}
inline int spi_device_transmit(void*, spi_transaction_t* t) {
    ++probes;
    if (scenario == "floating-miso" || scenario == "pull-read-error" ||
        scenario == "pull-restore-error" || scenario == "driven-tail-ff") {
        if (misoPull == GPIO_PULLDOWN_ONLY && scenario == "pull-read-error")
            return ESP_FAIL;
        if (misoPull == GPIO_PULLUP_ONLY || scenario == "driven-tail-ff") {
            t->rx_data[0] = 0x07;
            t->rx_data[1] = t->rx_data[2] = 0xff;
        } else {
            memset(t->rx_data, 0, 3);
        }
        return ESP_OK;
    }
    memset(t->rx_data, scenario == "absent" ? 255 : scenario == "absent-zero" ? 0 : 0xef, 4);
    return 0;
}
struct esp_blockdev_t;
using esp_blockdev_handle_t = esp_blockdev_t*;
struct Ops {
    int (*read)(esp_blockdev_t*, uint8_t*, size_t, uint64_t, size_t);
    int (*write)(esp_blockdev_t*, const uint8_t*, uint64_t, size_t);
    int (*sync)(esp_blockdev_t*);
    int (*release)(esp_blockdev_t*);
};
struct esp_blockdev_t {
    struct {
        uint64_t disk_size;
        size_t read_size, write_size;
    } geometry;
    Ops* ops;
};
inline uint64_t ioAddress = 0;
inline size_t ioSize = 0;
inline int readBlock(esp_blockdev_t*, uint8_t*, size_t, uint64_t a, size_t b) {
    ioAddress = a;
    ioSize = b;
    return 0;
}
inline int writeBlock(esp_blockdev_t*, const uint8_t*, uint64_t a, size_t b) {
    ioAddress = a;
    ioSize = b;
    return 0;
}
inline int syncBlock(esp_blockdev_t*) {
    ++syncs;
    return scenario == "sync-error" || scenario == "format-sync-error" ? -1 : 0;
}
inline int releaseBlock(esp_blockdev_t*) {
    ++releases;
    return 0;
}
inline Ops ops = {readBlock, writeBlock, syncBlock, releaseBlock};
inline esp_blockdev_t block = {{120ull * 1024 * 1024, 2048, 2048}, &ops};
constexpr int SPI_NAND_IO_MODE_SIO = 0;
struct spi_nand_flash_config_t {
    void* device_handle;
    int io_mode, flags;
    uint8_t gc_factor;
};
inline int nand_flash_get_blockdev(spi_nand_flash_config_t*, esp_blockdev_t** out) {
    ++nandProbes;
    if (scenario == "unknown-chip")
        return ESP_ERR_NOT_FOUND;
    if (scenario == "driven-tail-ff")
        return ESP_ERR_INVALID_RESPONSE;
    *out = &block;
    return 0;
}
inline int spi_nand_flash_wl_get_blockdev(esp_blockdev_t*, esp_blockdev_t** out) {
    if (scenario == "wl-error")
        return ESP_ERR_NO_MEM;
    *out = &block;
    return 0;
}
using BYTE = uint8_t;
using WORD = uint16_t;
using DWORD = uint32_t;
using UINT = unsigned;
using DSTATUS = int;
using DRESULT = int;
using FRESULT = int;
constexpr int FF_DRV_NOT_USED = 255, FF_MIN_SS = 512, FF_MAX_SS = 4096, STA_NOINIT = 1,
              RES_PARERR = 1, RES_OK = 0, RES_ERROR = 2, RES_NOTRDY = 3, CTRL_SYNC = 0,
              GET_SECTOR_COUNT = 1, GET_SECTOR_SIZE = 2, GET_BLOCK_SIZE = 3, FR_OK = 0,
              FR_NO_FILESYSTEM = 13, FM_ANY = 7, FM_SFD = 8;
struct ff_diskio_impl_t {
    DSTATUS (*init)(BYTE);
    DSTATUS (*status)(BYTE);
    DRESULT (*read)(BYTE, BYTE*, DWORD, UINT);
    DRESULT (*write)(BYTE, const BYTE*, DWORD, UINT);
    DRESULT (*ioctl)(BYTE, BYTE, void*);
};
inline int ff_diskio_get_drive(BYTE* out) {
    *out = 1;
    return 0;
}
inline void ff_diskio_register(BYTE, const ff_diskio_impl_t*) {
}
inline void ff_diskio_unregister(BYTE) {
}
struct FATFS {
    unsigned csize = 2;
};
struct MKFS_PARM {
    unsigned fmt, n_fat, au_size;
};
struct esp_vfs_fat_conf_t {
    const char *base_path, *fat_drive;
    size_t max_files;
};
inline FATFS fakeFs;
inline int esp_vfs_fat_register(const esp_vfs_fat_conf_t*, FATFS** out) {
    *out = &fakeFs;
    return 0;
}
inline int esp_vfs_fat_unregister_path(const char*) {
    return 0;
}
inline int f_mount(FATFS* fs, const char*, int) {
    if (!fs)
        return FR_OK;
    if (scenario == "io-error")
        return 1;
    return fatExists ? FR_OK : FR_NO_FILESYSTEM;
}
inline int f_mkfs(const char*, const MKFS_PARM* p, void*, UINT) {
    if (scenario == "format-error") {
        ++formats;
        return 1;
    }
    ++formats;
    fatExists = true;
    fakeFs.csize = p->au_size / 2048;
    return 0;
}
namespace ResourceFs {
inline int mount() {
    return 0;
}
inline const char* basePath() {
    return "/res";
}
} // namespace ResourceFs
#define NAND_HOLD_PIN 9
#define NAND_WP_PIN 14
#define NAND_DI_PIN 11
#define NAND_DO_PIN 13
#define NAND_SCK_PIN 12
#define NAND_CS_PIN 10

inline int esp_vfs_fat_register(const char*, const char*, size_t, FATFS** out) {
    *out = &fakeFs;
    return 0;
}
using spi_nand_flash_device_t = esp_blockdev_t;
inline int spi_nand_flash_init_device(spi_nand_flash_config_t* c, spi_nand_flash_device_t** out) {
    if (scenario == "wl-error")
        return ESP_ERR_NO_MEM;
    return nand_flash_get_blockdev(c, out);
}
inline int spi_nand_flash_get_sector_size(spi_nand_flash_device_t*, uint32_t* out) {
    *out = block.geometry.read_size;
    return 0;
}
inline int spi_nand_flash_get_capacity(spi_nand_flash_device_t*, uint32_t* out) {
    *out = block.geometry.disk_size / block.geometry.read_size;
    return 0;
}
inline int spi_nand_flash_read_sector(spi_nand_flash_device_t* b, uint8_t* data, uint32_t sector) {
    return readBlock(b, data, 2048, uint64_t(sector) * 2048, 2048);
}
inline int spi_nand_flash_write_sector(spi_nand_flash_device_t* b, const uint8_t* data,
                                       uint32_t sector) {
    return writeBlock(b, data, uint64_t(sector) * 2048, 2048);
}
inline int spi_nand_flash_sync(spi_nand_flash_device_t* b) {
    return syncBlock(b);
}
inline int spi_nand_flash_deinit_device(spi_nand_flash_device_t* b) {
    return releaseBlock(b);
}
