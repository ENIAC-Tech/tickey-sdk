// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once

#include <stdint.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_err.h"
#include "power/Aw32001RegisterPolicy.h"

class Aw32001Charger : private Aw32001RegisterIo {
public:
    enum class ChargeStatus : uint8_t {
        NotCharging = 0,
        PreCharge = 1,
        Charging = 2,
        Done = 3,
        Unknown = 0xff,
    };

    typedef struct {
        i2c_port_num_t port = I2C_NUM_0;
        gpio_num_t sda = GPIO_NUM_NC;
        gpio_num_t scl = GPIO_NUM_NC;
        gpio_num_t int_pin = GPIO_NUM_NC;
        uint32_t frequency_hz = 400000;
        uint32_t timeout_ms = 100;
        uint16_t initial_charge_voltage_mv = 3900;
    } Config_t;

    typedef struct {
        uint8_t system_status = 0;
        uint8_t fault = 0;
        uint8_t power_on_config = 0;
        uint8_t charge_current = 0;
        uint8_t charge_voltage = 0;
        int int_level = -1;
        ChargeStatus charge_status = ChargeStatus::Unknown;
        bool charging_enabled = false;
        bool power_good = false;
        bool ppm_active = false;
        bool thermal_regulation = false;
        bool watchdog_fault = false;
    } Status_t;

    esp_err_t init(const Config_t& config);
    esp_err_t setChargingEnabled(bool enabled);
    esp_err_t setPowerGoodWakeOnly(bool enabled);
    esp_err_t setChargeVoltageMv(uint16_t voltage_mv);
    esp_err_t readChargeVoltageMv(uint16_t* voltage_mv) const;
    esp_err_t enterShippingMode();
    esp_err_t readShippingArmed(bool* armed) const;
    esp_err_t readStatus(Status_t* out) const;
    bool isReady() const { return _ready; }

    static const char* chargeStatusName(ChargeStatus status);

private:
    esp_err_t _configureBusAndInterrupt();
    esp_err_t _addDevice();
    esp_err_t _readReg(uint8_t reg, uint8_t* value) const;
    esp_err_t _writeReg(uint8_t reg, uint8_t value) const;
    esp_err_t _updateBits(uint8_t reg, uint8_t mask, uint8_t value) const;
    esp_err_t _configureDefaults();
    int read(uint8_t reg, uint8_t* value) const override;
    int write(uint8_t reg, uint8_t value) override;

    Config_t _config = {};
    i2c_master_bus_handle_t _bus_handle = nullptr;
    i2c_master_dev_handle_t _dev_handle = nullptr;
    bool _owns_bus = false;
    bool _ready = false;
};
