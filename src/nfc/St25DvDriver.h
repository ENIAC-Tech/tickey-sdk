// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
/**
 * @file St25DvDriver.h
 * @brief ST25DV04K Type 5 NFC tag driver over I2C.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_err.h"

class St25DvDriver {
public:
    typedef struct {
        i2c_port_num_t port = -1;
        gpio_num_t sda = GPIO_NUM_NC;
        gpio_num_t scl = GPIO_NUM_NC;
        gpio_num_t gpo = GPIO_NUM_NC;
        uint32_t frequency_hz = 0;
        uint32_t timeout_ms = 0;
    } Config_t;

    typedef struct {
        bool ready;
        bool formatted;
        bool writable;
        uint8_t gpo_control_dyn;
        uint8_t interrupt_status_dyn;
        uint16_t current_ndef_len;
        uint16_t max_ndef_bytes;
    } Status_t;

    // GPO_CTRL_Dyn (0x2000) contains interrupt enable controls, not busy state.
    static constexpr uint8_t kGpoCtrlDynRfUserEnable = 1u << 0;
    static constexpr uint8_t kGpoCtrlDynRfActivityEnable = 1u << 1;
    static constexpr uint8_t kGpoCtrlDynRfInterruptEnable = 1u << 2;
    static constexpr uint8_t kGpoCtrlDynFieldChangeEnable = 1u << 3;
    static constexpr uint8_t kGpoCtrlDynRfPutMessageEnable = 1u << 4;
    static constexpr uint8_t kGpoCtrlDynRfGetMessageEnable = 1u << 5;
    static constexpr uint8_t kGpoCtrlDynRfWriteEnable = 1u << 6;
    static constexpr uint8_t kGpoCtrlDynGpoEnable = 1u << 7;

    // IT_STS_Dyn (0x2005) contains latched RF events and clears when read.
    static constexpr uint8_t kItStatusDynRfUser = 1u << 0;
    static constexpr uint8_t kItStatusDynRfActivity = 1u << 1;
    static constexpr uint8_t kItStatusDynRfInterrupt = 1u << 2;
    static constexpr uint8_t kItStatusDynFieldFalling = 1u << 3;
    static constexpr uint8_t kItStatusDynFieldRising = 1u << 4;
    static constexpr uint8_t kItStatusDynRfPutMessage = 1u << 5;
    static constexpr uint8_t kItStatusDynRfGetMessage = 1u << 6;
    static constexpr uint8_t kItStatusDynRfWrite = 1u << 7;

    static constexpr uint16_t kUserMemoryBytes = 512u;
    static constexpr uint16_t kCcFileLen = 4u;
    static constexpr uint16_t kMaxNdefBytes = 448u;

    St25DvDriver() = default;
    St25DvDriver(const St25DvDriver&) = delete;
    St25DvDriver& operator=(const St25DvDriver&) = delete;

    esp_err_t init(const Config_t& config);
    void deinit();
    esp_err_t clearNdef();
    esp_err_t writeNdef(const uint8_t* ndef, size_t len);
    esp_err_t readNdef(uint8_t* out, size_t out_cap, size_t* out_len);
    esp_err_t readUid(uint8_t out[8]);
    esp_err_t readStatus(Status_t* out);
    esp_err_t setRfActivityEventEnabled(bool enabled);
    esp_err_t readAndClearInterruptStatus(uint8_t* out);

    bool isReady() const { return _ready; }
    uint16_t maxNdefBytes() const { return kMaxNdefBytes; }

private:
    static constexpr uint8_t kUserI2cAddr = 0x53;
    static constexpr uint8_t kSystemI2cAddr = 0x57;

    static constexpr uint16_t kRegGpo1 = 0x0000;
    static constexpr uint16_t kRegRfMngmt = 0x0003;
    static constexpr uint16_t kRegEndA1 = 0x0005;
    static constexpr uint16_t kRegI2cSs = 0x000B;
    static constexpr uint16_t kRegLockCcFile = 0x000C;
    static constexpr uint16_t kRegI2cCfg = 0x000E;
    static constexpr uint16_t kRegMemSize = 0x0014;
    static constexpr uint16_t kRegBlockSize = 0x0016;
    static constexpr uint16_t kRegIcRef = 0x0017;
    static constexpr uint16_t kRegUidBase = 0x0018;
    static constexpr uint16_t kRegI2cPassword = 0x0900;
    static constexpr uint16_t kRegGpoCtrlDyn = 0x2000;
    static constexpr uint16_t kRegI2cSsoDyn = 0x2004;
    static constexpr uint16_t kRegItStsDyn = 0x2005;

    static constexpr uint8_t kT5tNdefTlv = 0x03;
    static constexpr uint8_t kT5tTerminatorTlv = 0xFE;
    static constexpr uint8_t kT5tExtendedLen = 0xFF;

    Config_t _config = {};
    bool _ready = false;
    bool _owns_bus = false;
    i2c_master_bus_handle_t _bus_handle = nullptr;
    i2c_master_dev_handle_t _user_dev_handle = nullptr;
    i2c_master_dev_handle_t _system_dev_handle = nullptr;

    esp_err_t _checkBusIdle() const;
    esp_err_t _addDevice(uint8_t addr, i2c_master_dev_handle_t* out);
    i2c_master_dev_handle_t _deviceForAddr(uint8_t addr) const;
    bool _probe(uint8_t addr);
    esp_err_t _waitReady(uint8_t addr);
    esp_err_t _read(uint8_t addr, uint16_t reg, uint8_t* data, size_t len);
    esp_err_t _read8(uint8_t addr, uint16_t reg, uint8_t* value);
    esp_err_t _write(uint8_t addr, uint16_t reg, const uint8_t* data, size_t len);
    bool _isType5CcFile(const uint8_t* data, size_t len) const;
    esp_err_t _logIdentity();
    esp_err_t _enableRfWakeGpo();
    esp_err_t _presentI2cPassword(const uint8_t password[8]);
    esp_err_t _setDefaultI2cSecuritySession(bool open);
    void _logAccessConfig();
};
