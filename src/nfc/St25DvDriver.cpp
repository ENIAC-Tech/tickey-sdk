// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
/**
 * @file St25DvDriver.cpp
 * @brief ST25DV04K Type 5 NFC tag driver implementation.
 */

#include "St25DvDriver.h"

#include <inttypes.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_check.h"
#include "esp_log.h"

static const char* TAG = "st25dv";

// ST25DV04K exposes 508 bytes; Type 5 CC MLEN covers bytes after the 4-byte CC file.
static constexpr uint8_t kType5CcFile[St25DvDriver::kCcFileLen] = {
    0xE1,
    0x40,
    0x3F,
    0x00,
};
static constexpr uint8_t kType5CcSmartphoneMlen = 0x40;

esp_err_t St25DvDriver::init(const Config_t& config) {
    if (_bus_handle != nullptr || _user_dev_handle != nullptr || _system_dev_handle != nullptr) {
        deinit();
    }

    _config = config;
    _ready = false;
    _owns_bus = false;
    _bus_handle = nullptr;
    _user_dev_handle = nullptr;
    _system_dev_handle = nullptr;

    // Only tear down the shared charger bus if this driver created it.
    esp_err_t err = i2c_master_get_bus_handle(_config.port, &_bus_handle);
    if (err == ESP_OK) {
        _owns_bus = false;
    } else {
        ESP_RETURN_ON_ERROR(_checkBusIdle(), TAG, "I2C bus not idle");

        i2c_master_bus_config_t bus_cfg = {};
        bus_cfg.i2c_port = _config.port;
        bus_cfg.sda_io_num = _config.sda;
        bus_cfg.scl_io_num = _config.scl;
        bus_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
        bus_cfg.glitch_ignore_cnt = 7;
        bus_cfg.flags.enable_internal_pullup = true;

        err = i2c_new_master_bus(&bus_cfg, &_bus_handle);
        ESP_RETURN_ON_ERROR(err, TAG, "i2c_new_master_bus failed");
        _owns_bus = true;
    }

    if (_config.gpo >= 0) {
        gpio_config_t gpo_cfg = {};
        gpo_cfg.pin_bit_mask = (1ULL << _config.gpo);
        gpo_cfg.mode = GPIO_MODE_INPUT;
        gpo_cfg.pull_up_en = GPIO_PULLUP_DISABLE;
        gpo_cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
        gpo_cfg.intr_type = GPIO_INTR_DISABLE;
        ESP_RETURN_ON_ERROR(gpio_config(&gpo_cfg), TAG, "GPO gpio_config failed");
    }

    const bool user_present = _probe(kUserI2cAddr);
    const bool system_present = _probe(kSystemI2cAddr);
    ESP_LOGI(TAG, "ST25DV addr 0x%02x -> %s", kUserI2cAddr, user_present ? "ACK" : "NACK");
    ESP_LOGI(TAG, "ST25DV addr 0x%02x -> %s", kSystemI2cAddr, system_present ? "ACK" : "NACK");
    if (!user_present || !system_present) {
        deinit();
        return ESP_ERR_NOT_FOUND;
    }

    err = _addDevice(kUserI2cAddr, &_user_dev_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "user device add failed: %s", esp_err_to_name(err));
        deinit();
        return err;
    }
    err = _addDevice(kSystemI2cAddr, &_system_dev_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "system device add failed: %s", esp_err_to_name(err));
        deinit();
        return err;
    }

    err = _logIdentity();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "identity read failed: %s", esp_err_to_name(err));
        deinit();
        return err;
    }

    uint8_t gpo_cfg_reg = 0;
    if (_read8(kSystemI2cAddr, kRegGpo1, &gpo_cfg_reg) == ESP_OK) {
        ESP_LOGI(TAG, "GPO1 config = 0x%02x", gpo_cfg_reg);
    }
    if (_config.gpo >= 0) {
        err = _enableRfWakeGpo();
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "GPO RF wake setup failed: %s", esp_err_to_name(err));
        }
    }
    _logAccessConfig();

    _ready = true;
    return ESP_OK;
}

void St25DvDriver::deinit() {
    const bool reset_i2c_pins = _owns_bus || _bus_handle == nullptr;

    if (_user_dev_handle != nullptr) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(i2c_master_bus_rm_device(_user_dev_handle));
        _user_dev_handle = nullptr;
    }
    if (_system_dev_handle != nullptr) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(i2c_master_bus_rm_device(_system_dev_handle));
        _system_dev_handle = nullptr;
    }
    if (_bus_handle != nullptr && _owns_bus) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(i2c_del_master_bus(_bus_handle));
    }
    _bus_handle = nullptr;
    _owns_bus = false;
    _ready = false;

    if (reset_i2c_pins && _config.sda >= 0) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(gpio_reset_pin(_config.sda));
    }
    if (reset_i2c_pins && _config.scl >= 0) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(gpio_reset_pin(_config.scl));
    }
    if (_config.gpo >= 0) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(gpio_reset_pin(_config.gpo));
    }
}

esp_err_t St25DvDriver::clearNdef() {
    if (!_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    const uint8_t empty_tlv[] = {
        kT5tNdefTlv,
        0x00,
        kT5tTerminatorTlv,
    };
    esp_err_t err = _write(kUserI2cAddr, 0x0000, kType5CcFile, sizeof(kType5CcFile));
    if (err == ESP_OK) {
        err = _write(kUserI2cAddr, kCcFileLen, empty_tlv, sizeof(empty_tlv));
    }
    return err;
}

esp_err_t St25DvDriver::writeNdef(const uint8_t* ndef, size_t len) {
    if (!_ready)
        return ESP_ERR_INVALID_STATE;
    if (ndef == nullptr || len == 0)
        return ESP_ERR_INVALID_ARG;
    if (len > kMaxNdefBytes)
        return ESP_ERR_INVALID_SIZE;

    // Type 5 uses 0xff as the marker for a two-byte, big-endian length.
    const bool extended = len >= kT5tExtendedLen;
    const size_t tlv_header_len = extended ? 4u : 2u;
    const size_t tlv_len = tlv_header_len + len + 1u;
    if (kCcFileLen + tlv_len > kUserMemoryBytes) {
        return ESP_ERR_INVALID_SIZE;
    }

    uint8_t tlv[kUserMemoryBytes - kCcFileLen] = {};
    size_t offset = 0;
    tlv[offset++] = kT5tNdefTlv;
    if (extended) {
        tlv[offset++] = kT5tExtendedLen;
        tlv[offset++] = static_cast<uint8_t>((len >> 8) & 0xFF);
        tlv[offset++] = static_cast<uint8_t>(len & 0xFF);
    } else {
        tlv[offset++] = static_cast<uint8_t>(len);
    }
    memcpy(&tlv[offset], ndef, len);
    offset += len;
    tlv[offset++] = kT5tTerminatorTlv;

    esp_err_t err = _write(kUserI2cAddr, 0x0000, kType5CcFile, sizeof(kType5CcFile));
    if (err == ESP_OK) {
        err = _write(kUserI2cAddr, kCcFileLen, tlv, offset);
    }
    if (err != ESP_OK) {
        _logAccessConfig();
        ESP_LOGE(TAG, "NDEF write failed: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "NDEF programmed: %u bytes", static_cast<unsigned>(len));
    return ESP_OK;
}

esp_err_t St25DvDriver::readNdef(uint8_t* out, size_t out_cap, size_t* out_len) {
    if (!_ready)
        return ESP_ERR_INVALID_STATE;
    if (out == nullptr || out_len == nullptr)
        return ESP_ERR_INVALID_ARG;
    *out_len = 0;

    uint8_t cc_file[kCcFileLen] = {};
    ESP_RETURN_ON_ERROR(_read(kUserI2cAddr, 0x0000, cc_file, sizeof(cc_file)), TAG,
                        "read NDEF CC file failed");

    if (!_isType5CcFile(cc_file, sizeof(cc_file))) {
        return ESP_ERR_NOT_FOUND;
    }

    uint8_t tlv_header[2] = {};
    ESP_RETURN_ON_ERROR(_read(kUserI2cAddr, kCcFileLen, tlv_header, sizeof(tlv_header)), TAG,
                        "read NDEF TLV header failed");
    if (tlv_header[0] != kT5tNdefTlv) {
        return ESP_ERR_NOT_FOUND;
    }

    size_t payload_offset = kCcFileLen + sizeof(tlv_header);
    size_t ndef_len = tlv_header[1];
    if (ndef_len == kT5tExtendedLen) {
        uint8_t extended_length[2] = {};
        ESP_RETURN_ON_ERROR(_read(kUserI2cAddr, static_cast<uint16_t>(payload_offset),
                                  extended_length, sizeof(extended_length)),
                            TAG, "read extended NDEF length failed");
        ndef_len = (static_cast<size_t>(extended_length[0]) << 8) | extended_length[1];
        payload_offset += sizeof(extended_length);
    }
    if (ndef_len > out_cap || payload_offset > kUserMemoryBytes ||
        ndef_len > kUserMemoryBytes - payload_offset) {
        return ESP_ERR_INVALID_SIZE;
    }

    if (ndef_len > 0) {
        ESP_RETURN_ON_ERROR(
            _read(kUserI2cAddr, static_cast<uint16_t>(payload_offset), out, ndef_len), TAG,
            "read NDEF payload failed");
    }
    *out_len = ndef_len;
    return ESP_OK;
}

esp_err_t St25DvDriver::readStatus(Status_t* out) {
    if (out == nullptr)
        return ESP_ERR_INVALID_ARG;
    memset(out, 0, sizeof(*out));
    out->ready = _ready;
    out->max_ndef_bytes = kMaxNdefBytes;
    if (!_ready)
        return ESP_OK;

    uint8_t lock_ccfile = 0;
    (void)_read8(kUserI2cAddr, kRegGpoCtrlDyn, &out->gpo_control_dyn);
    (void)readAndClearInterruptStatus(&out->interrupt_status_dyn);
    if (_read8(kSystemI2cAddr, kRegLockCcFile, &lock_ccfile) == ESP_OK) {
        out->writable = lock_ccfile == 0;
    } else {
        out->writable = true;
    }

    uint8_t header[kCcFileLen + 4u] = {};
    const esp_err_t read_err = _read(kUserI2cAddr, 0x0000, header, sizeof(header));
    if (read_err == ESP_OK && _isType5CcFile(header, sizeof(header)) &&
        header[kCcFileLen] == kT5tNdefTlv) {
        out->formatted = true;
        if (header[kCcFileLen + 1u] == kT5tExtendedLen) {
            out->current_ndef_len =
                (static_cast<uint16_t>(header[kCcFileLen + 2u]) << 8) | header[kCcFileLen + 3u];
        } else {
            out->current_ndef_len = header[kCcFileLen + 1u];
        }
    }
    return ESP_OK;
}

esp_err_t St25DvDriver::setRfActivityEventEnabled(bool enabled) {
    if (!_ready)
        return ESP_ERR_INVALID_STATE;

    uint8_t gpo = 0;
    ESP_RETURN_ON_ERROR(_read8(kSystemI2cAddr, kRegGpo1, &gpo), TAG, "read GPO config failed");
    const uint8_t desired = enabled ? static_cast<uint8_t>(gpo | kGpoCtrlDynRfActivityEnable)
                                    : static_cast<uint8_t>(gpo & ~kGpoCtrlDynRfActivityEnable);

    uint8_t session = 0;
    ESP_RETURN_ON_ERROR(_read8(kUserI2cAddr, kRegI2cSsoDyn, &session), TAG,
                        "read I2C security session failed");
    if (desired == gpo) {
        if ((session & 0x01u) != 0u) {
            ESP_RETURN_ON_ERROR(_setDefaultI2cSecuritySession(false), TAG,
                                "close I2C security session failed");
        }
        return ESP_OK;
    }

    ESP_RETURN_ON_ERROR(_setDefaultI2cSecuritySession(true), TAG,
                        "open I2C security session failed");
    const esp_err_t write_err = _write(kSystemI2cAddr, kRegGpo1, &desired, 1);
    const esp_err_t close_err = _setDefaultI2cSecuritySession(false);
    if (write_err != ESP_OK) {
        ESP_LOGE(TAG, "update GPO RF_ACTIVITY_EN failed: %s", esp_err_to_name(write_err));
        return write_err;
    }
    ESP_RETURN_ON_ERROR(close_err, TAG, "close I2C security session failed");

    uint8_t readback = 0;
    ESP_RETURN_ON_ERROR(_read8(kSystemI2cAddr, kRegGpo1, &readback), TAG,
                        "read back GPO config failed");
    if (readback != desired) {
        ESP_LOGE(TAG, "GPO config verify failed: expected=0x%02x actual=0x%02x", desired, readback);
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "GPO RF_ACTIVITY_EN %s: 0x%02x -> 0x%02x", enabled ? "enabled" : "disabled", gpo,
             readback);
    return ESP_OK;
}

esp_err_t St25DvDriver::readAndClearInterruptStatus(uint8_t* out) {
    if (!_ready)
        return ESP_ERR_INVALID_STATE;
    if (out == nullptr)
        return ESP_ERR_INVALID_ARG;
    return _read8(kUserI2cAddr, kRegItStsDyn, out);
}

bool St25DvDriver::_isType5CcFile(const uint8_t* data, size_t len) const {
    if (data == nullptr || len < kCcFileLen) {
        return false;
    }
    return data[0] == kType5CcFile[0] && data[1] == kType5CcFile[1] &&
           (data[2] == kType5CcFile[2] || data[2] == kType5CcSmartphoneMlen) &&
           data[3] == kType5CcFile[3];
}

esp_err_t St25DvDriver::_checkBusIdle() const {
    gpio_config_t pin_cfg = {};
    pin_cfg.pin_bit_mask = (1ULL << _config.sda) | (1ULL << _config.scl);
    pin_cfg.mode = GPIO_MODE_INPUT;
    pin_cfg.pull_up_en = GPIO_PULLUP_ENABLE;
    pin_cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    pin_cfg.intr_type = GPIO_INTR_DISABLE;
    ESP_RETURN_ON_ERROR(gpio_config(&pin_cfg), TAG, "I2C idle gpio_config failed");

    vTaskDelay(pdMS_TO_TICKS(2));
    const int sda_level = gpio_get_level(_config.sda);
    const int scl_level = gpio_get_level(_config.scl);
    if (sda_level == 0 || scl_level == 0) {
        ESP_LOGW(TAG,
                 "I2C bus held low before init (SDA GPIO%d=%d SCL GPIO%d=%d); "
                 "check NFC pins/pull-ups",
                 static_cast<int>(_config.sda), sda_level, static_cast<int>(_config.scl),
                 scl_level);
        return ESP_ERR_NOT_FOUND;
    }
    return ESP_OK;
}

esp_err_t St25DvDriver::_addDevice(uint8_t addr, i2c_master_dev_handle_t* out) {
    if (_bus_handle == nullptr || out == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }

    i2c_device_config_t dev_cfg = {};
    dev_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev_cfg.device_address = addr;
    dev_cfg.scl_speed_hz = _config.frequency_hz;

    return i2c_master_bus_add_device(_bus_handle, &dev_cfg, out);
}

i2c_master_dev_handle_t St25DvDriver::_deviceForAddr(uint8_t addr) const {
    if (addr == kUserI2cAddr) {
        return _user_dev_handle;
    }
    if (addr == kSystemI2cAddr) {
        return _system_dev_handle;
    }
    return nullptr;
}

bool St25DvDriver::_probe(uint8_t addr) {
    if (_bus_handle == nullptr)
        return false;
    return i2c_master_probe(_bus_handle, addr, static_cast<int>(_config.timeout_ms)) == ESP_OK;
}

esp_err_t St25DvDriver::_waitReady(uint8_t addr) {
    for (int i = 0; i < 50; ++i) {
        if (_probe(addr))
            return ESP_OK;
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    return ESP_ERR_TIMEOUT;
}

esp_err_t St25DvDriver::_read(uint8_t addr, uint16_t reg, uint8_t* data, size_t len) {
    i2c_master_dev_handle_t dev_handle = _deviceForAddr(addr);
    if (dev_handle == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }

    const uint8_t reg_buf[2] = {
        static_cast<uint8_t>(reg >> 8),
        static_cast<uint8_t>(reg & 0xFF),
    };
    return i2c_master_transmit_receive(dev_handle, reg_buf, sizeof(reg_buf), data, len,
                                       static_cast<int>(_config.timeout_ms));
}

esp_err_t St25DvDriver::_read8(uint8_t addr, uint16_t reg, uint8_t* value) {
    return _read(addr, reg, value, 1);
}

esp_err_t St25DvDriver::_write(uint8_t addr, uint16_t reg, const uint8_t* data, size_t len) {
    i2c_master_dev_handle_t dev_handle = _deviceForAddr(addr);
    if (dev_handle == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }

    while (len > 0) {
        const uint8_t buf[3] = {
            static_cast<uint8_t>(reg >> 8),
            static_cast<uint8_t>(reg & 0xFF),
            *data,
        };
        ESP_RETURN_ON_ERROR(
            i2c_master_transmit(dev_handle, buf, sizeof(buf), static_cast<int>(_config.timeout_ms)),
            TAG, "write byte failed");
        ESP_RETURN_ON_ERROR(_waitReady(addr), TAG, "write ready timeout");
        ++reg;
        ++data;
        --len;
    }
    return ESP_OK;
}

esp_err_t St25DvDriver::_logIdentity() {
    uint8_t ic_ref = 0;
    uint8_t uid[8] = {};
    uint8_t mem_size[2] = {};
    uint8_t block_size = 0;

    ESP_RETURN_ON_ERROR(_read8(kSystemI2cAddr, kRegIcRef, &ic_ref), TAG, "read IC ref failed");
    ESP_RETURN_ON_ERROR(readUid(uid), TAG, "read UID failed");
    ESP_RETURN_ON_ERROR(_read(kSystemI2cAddr, kRegMemSize, mem_size, sizeof(mem_size)), TAG,
                        "read mem size failed");
    ESP_RETURN_ON_ERROR(_read8(kSystemI2cAddr, kRegBlockSize, &block_size), TAG,
                        "read block size failed");

    const uint16_t last_block = (static_cast<uint16_t>(mem_size[1]) << 8) | mem_size[0];
    const uint16_t block_size_bytes = static_cast<uint16_t>(block_size) + 1u;
    const uint32_t eeprom_size_bytes = (static_cast<uint32_t>(last_block) + 1u) * block_size_bytes;
    ESP_LOGI(
        TAG,
        "ST25DV detected: IC_REF=0x%02x UID=%02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x EEPROM=%" PRIu32
        " bytes",
        ic_ref, uid[0], uid[1], uid[2], uid[3], uid[4], uid[5], uid[6], uid[7], eeprom_size_bytes);
    return ESP_OK;
}

esp_err_t St25DvDriver::readUid(uint8_t out[8]) {
    if (_system_dev_handle == nullptr || out == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    return _read(kSystemI2cAddr, kRegUidBase, out, 8);
}

esp_err_t St25DvDriver::_enableRfWakeGpo() {
    uint8_t gpo_cfg = 0;
    ESP_RETURN_ON_ERROR(_read8(kSystemI2cAddr, kRegGpo1, &gpo_cfg), TAG, "read GPO1 failed");
    if ((gpo_cfg & kGpoCtrlDynFieldChangeEnable) == 0) {
        ESP_LOGW(TAG, "GPO1 FIELD_CHANGE_EN is disabled (0x%02x); NFC RF wake may not pulse",
                 gpo_cfg);
    }

    const uint8_t gpo_dyn = kGpoCtrlDynGpoEnable;
    ESP_RETURN_ON_ERROR(_write(kUserI2cAddr, kRegGpoCtrlDyn, &gpo_dyn, 1), TAG,
                        "enable GPO_CTRL_Dyn failed");
    ESP_LOGI(TAG, "GPO RF wake enabled on GPIO%d", static_cast<int>(_config.gpo));
    return ESP_OK;
}

esp_err_t St25DvDriver::_presentI2cPassword(const uint8_t password[8]) {
    if (_system_dev_handle == nullptr || password == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }

    uint8_t command[19] = {
        static_cast<uint8_t>(kRegI2cPassword >> 8),
        static_cast<uint8_t>(kRegI2cPassword & 0xFF),
    };
    memcpy(command + 2, password, 8);
    command[10] = 0x09;
    memcpy(command + 11, password, 8);
    return i2c_master_transmit(_system_dev_handle, command, sizeof(command),
                               static_cast<int>(_config.timeout_ms));
}

esp_err_t St25DvDriver::_setDefaultI2cSecuritySession(bool open) {
    uint8_t password[8] = {};
    if (!open) {
        // Presenting an invalid password closes an existing security session.
        password[7] = 0x01;
    }
    ESP_RETURN_ON_ERROR(_presentI2cPassword(password), TAG, "present I2C password failed");

    uint8_t session = 0;
    ESP_RETURN_ON_ERROR(_read8(kUserI2cAddr, kRegI2cSsoDyn, &session), TAG,
                        "verify I2C security session failed");
    const bool is_open = (session & 0x01u) != 0u;
    return is_open == open ? ESP_OK : ESP_ERR_INVALID_STATE;
}

void St25DvDriver::_logAccessConfig() {
    uint8_t rf_mngmt = 0;
    uint8_t enda1 = 0;
    uint8_t i2css = 0;
    uint8_t lock_ccfile = 0;
    uint8_t i2c_cfg = 0;
    if (_read8(kSystemI2cAddr, kRegRfMngmt, &rf_mngmt) != ESP_OK ||
        _read8(kSystemI2cAddr, kRegEndA1, &enda1) != ESP_OK ||
        _read8(kSystemI2cAddr, kRegI2cSs, &i2css) != ESP_OK ||
        _read8(kSystemI2cAddr, kRegLockCcFile, &lock_ccfile) != ESP_OK ||
        _read8(kSystemI2cAddr, kRegI2cCfg, &i2c_cfg) != ESP_OK) {
        ESP_LOGW(TAG, "Failed to read access configuration");
        return;
    }
    ESP_LOGI(TAG,
             "access: RF_MNGMT=0x%02x ENDA1=0x%02x I2CSS=0x%02x LOCK_CCFILE=0x%02x I2C_CFG=0x%02x",
             rf_mngmt, enda1, i2css, lock_ccfile, i2c_cfg);
}
