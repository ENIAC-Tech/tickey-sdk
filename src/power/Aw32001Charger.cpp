// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "Aw32001Charger.h"

#include "esp_log.h"

static const char* TAG = "aw32001";

static constexpr uint8_t kAw32001I2cAddr = 0x49;
static constexpr uint8_t kRegChargeCurrent = 0x02;
static constexpr uint8_t kRegTerminationTimer = 0x05;
static constexpr uint8_t kRegMainControl = 0x06;
static constexpr uint8_t kRegSystemStatus = 0x08;
static constexpr uint8_t kRegFault = 0x09;
static constexpr uint8_t kRegPowerOnConfig = 0x01;
static constexpr uint8_t kRegChipId = 0x0a;

static constexpr uint8_t kExpectedChipId = 0x49;
static constexpr uint8_t kMaskChargingDisable = 0x08;
static constexpr uint8_t kMaskWatchdog = 0x60;
static constexpr uint8_t kMaskTerminationTimer = 0x18;
static constexpr uint8_t kValueTerminationTimer = 0x18;
static constexpr uint8_t kMaskInterruptControl = 0x1f;
static constexpr uint8_t kPowerGoodWakeOnly = 0x0f;
static Aw32001Charger::ChargeStatus decodeChargeStatus(uint8_t system_status) {
    const uint8_t raw = (system_status >> 3) & 0x03;
    switch (raw) {
    case 0:
        return Aw32001Charger::ChargeStatus::NotCharging;
    case 1:
        return Aw32001Charger::ChargeStatus::PreCharge;
    case 2:
        return Aw32001Charger::ChargeStatus::Charging;
    case 3:
        return Aw32001Charger::ChargeStatus::Done;
    default:
        return Aw32001Charger::ChargeStatus::Unknown;
    }
}

esp_err_t Aw32001Charger::init(const Config_t& config) {
    if (_dev_handle != nullptr) {
        return _ready ? ESP_OK : ESP_ERR_INVALID_STATE;
    }

    _config = config;
    _ready = false;
    _owns_bus = false;
    _bus_handle = nullptr;

    esp_err_t err = _configureBusAndInterrupt();
    if (err != ESP_OK) {
        return err;
    }

    err = _addDevice();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "add device failed: %s", esp_err_to_name(err));
        return err;
    }

    uint8_t chip_id = 0;
    err = _readReg(kRegChipId, &chip_id);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "chip id read failed: %s", esp_err_to_name(err));
        return err;
    }
    if (chip_id != kExpectedChipId) {
        ESP_LOGW(TAG, "unexpected chip id 0x%02x", chip_id);
        return ESP_ERR_NOT_FOUND;
    }

    err = _configureDefaults();
    if (err != ESP_OK) {
        return err;
    }

    _ready = true;
    err = setChargingEnabled(true);
    if (err != ESP_OK) {
        _ready = false;
        ESP_LOGW(TAG, "enable charging failed: %s", esp_err_to_name(err));
        return err;
    }

    err = setPowerGoodWakeOnly(false);
    if (err != ESP_OK) {
        _ready = false;
        ESP_LOGW(TAG, "restore runtime interrupt policy failed: %s", esp_err_to_name(err));
        return err;
    }

    Status_t status = {};
    if (readStatus(&status) == ESP_OK) {
        ESP_LOGI(TAG, "status=0x%02x fault=0x%02x charge=%s power_good=%d int=%d",
                 status.system_status, status.fault, chargeStatusName(status.charge_status),
                 status.power_good ? 1 : 0, status.int_level);
    }

    return ESP_OK;
}

esp_err_t Aw32001Charger::setChargingEnabled(bool enabled) {
    if (!_ready || _dev_handle == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    return _updateBits(kRegPowerOnConfig, kMaskChargingDisable, enabled ? 0 : kMaskChargingDisable);
}

esp_err_t Aw32001Charger::setPowerGoodWakeOnly(bool enabled) {
    if (!_ready || _dev_handle == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    return _updateBits(kRegMainControl, kMaskInterruptControl, enabled ? kPowerGoodWakeOnly : 0u);
}

esp_err_t Aw32001Charger::setChargeVoltageMv(uint16_t voltage_mv) {
    if (!_ready || _dev_handle == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    return static_cast<esp_err_t>(Aw32001RegisterPolicy::setChargeVoltageMv(*this, voltage_mv));
}

esp_err_t Aw32001Charger::readChargeVoltageMv(uint16_t* voltage_mv) const {
    if (!_ready || _dev_handle == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    return static_cast<esp_err_t>(Aw32001RegisterPolicy::readChargeVoltageMv(*this, voltage_mv));
}

esp_err_t Aw32001Charger::enterShippingMode() {
    if (!_ready || _dev_handle == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    return static_cast<esp_err_t>(Aw32001RegisterPolicy::enterShippingMode(*this));
}

esp_err_t Aw32001Charger::readShippingArmed(bool* armed) const {
    if (!_ready || _dev_handle == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    return static_cast<esp_err_t>(Aw32001RegisterPolicy::readShippingArmed(*this, armed));
}

esp_err_t Aw32001Charger::readStatus(Status_t* out) const {
    if (out == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    if (!_ready || _dev_handle == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }

    Status_t status = {};
    esp_err_t err = _readReg(kRegSystemStatus, &status.system_status);
    if (err != ESP_OK) {
        return err;
    }
    err = _readReg(kRegFault, &status.fault);
    if (err != ESP_OK) {
        return err;
    }
    err = _readReg(kRegPowerOnConfig, &status.power_on_config);
    if (err != ESP_OK) {
        return err;
    }
    err = _readReg(kRegChargeCurrent, &status.charge_current);
    if (err != ESP_OK) {
        return err;
    }
    err = _readReg(Aw32001RegisterPolicy::kRegChargeVoltage, &status.charge_voltage);
    if (err != ESP_OK) {
        return err;
    }

    if (_config.int_pin >= 0) {
        status.int_level = gpio_get_level(_config.int_pin);
    }
    status.charge_status = decodeChargeStatus(status.system_status);
    status.charging_enabled = (status.power_on_config & kMaskChargingDisable) == 0;
    status.power_good = (status.system_status & 0x02) != 0;
    status.ppm_active = (status.system_status & 0x04) != 0;
    status.thermal_regulation = (status.system_status & 0x01) != 0;
    status.watchdog_fault = (status.system_status & 0x80) != 0;
    *out = status;
    return ESP_OK;
}

const char* Aw32001Charger::chargeStatusName(ChargeStatus status) {
    switch (status) {
    case ChargeStatus::NotCharging:
        return "not_charging";
    case ChargeStatus::PreCharge:
        return "pre_charge";
    case ChargeStatus::Charging:
        return "charging";
    case ChargeStatus::Done:
        return "done";
    case ChargeStatus::Unknown:
        return "unknown";
    default:
        return "invalid";
    }
}

esp_err_t Aw32001Charger::_addDevice() {
    if (_bus_handle == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }

    i2c_device_config_t dev_cfg = {};
    dev_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev_cfg.device_address = kAw32001I2cAddr;
    dev_cfg.scl_speed_hz = _config.frequency_hz;
    return i2c_master_bus_add_device(_bus_handle, &dev_cfg, &_dev_handle);
}

esp_err_t Aw32001Charger::_readReg(uint8_t reg, uint8_t* value) const {
    if (_dev_handle == nullptr || value == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    return i2c_master_transmit_receive(_dev_handle, &reg, 1, value, 1,
                                       static_cast<int>(_config.timeout_ms));
}

esp_err_t Aw32001Charger::_writeReg(uint8_t reg, uint8_t value) const {
    if (_dev_handle == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    const uint8_t buf[2] = {reg, value};
    return i2c_master_transmit(_dev_handle, buf, sizeof(buf), static_cast<int>(_config.timeout_ms));
}

esp_err_t Aw32001Charger::_updateBits(uint8_t reg, uint8_t mask, uint8_t value) const {
    uint8_t current = 0;
    esp_err_t err = _readReg(reg, &current);
    if (err != ESP_OK) {
        return err;
    }
    const uint8_t next = static_cast<uint8_t>((current & ~mask) | (value & mask));
    if (next == current) {
        return ESP_OK;
    }
    return _writeReg(reg, next);
}

esp_err_t Aw32001Charger::_configureDefaults() {
    esp_err_t err = _updateBits(kRegTerminationTimer, kMaskWatchdog, 0);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "disable watchdog failed: %s", esp_err_to_name(err));
        return err;
    }

    err = _updateBits(kRegTerminationTimer, kMaskTerminationTimer, kValueTerminationTimer);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "termination/timer setup failed: %s", esp_err_to_name(err));
        return err;
    }

    err = static_cast<esp_err_t>(Aw32001RegisterPolicy::setAndVerifyChargeVoltageMv(
        *this, _config.initial_charge_voltage_mv));
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "initial charge voltage %umV setup/readback failed: %s",
                 _config.initial_charge_voltage_mv, esp_err_to_name(err));
        return err;
    }
    return ESP_OK;
}

int Aw32001Charger::read(uint8_t reg, uint8_t* value) const {
    return static_cast<int>(_readReg(reg, value));
}

int Aw32001Charger::write(uint8_t reg, uint8_t value) {
    return static_cast<int>(_writeReg(reg, value));
}

// The NFC tag and charger share I2C0. Reuse a bus configured by another owner.
esp_err_t Aw32001Charger::_configureBusAndInterrupt() {
    i2c_master_bus_config_t bus_cfg = {};
    bus_cfg.i2c_port = _config.port;
    bus_cfg.sda_io_num = _config.sda;
    bus_cfg.scl_io_num = _config.scl;
    bus_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    bus_cfg.glitch_ignore_cnt = 7;
    bus_cfg.flags.enable_internal_pullup = true;

    esp_err_t err = i2c_new_master_bus(&bus_cfg, &_bus_handle);
    if (err == ESP_ERR_INVALID_STATE) {
        err = i2c_master_get_bus_handle(_config.port, &_bus_handle);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "i2c_master_get_bus_handle failed: %s", esp_err_to_name(err));
            return err;
        }
    } else if (err != ESP_OK) {
        ESP_LOGW(TAG, "i2c_new_master_bus failed: %s", esp_err_to_name(err));
        return err;
    } else {
        _owns_bus = true;
    }

    if (_config.int_pin >= 0) {
        gpio_config_t int_cfg = {};
        int_cfg.pin_bit_mask = 1ULL << _config.int_pin;
        int_cfg.mode = GPIO_MODE_INPUT;
        int_cfg.pull_up_en = GPIO_PULLUP_ENABLE;
        int_cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
        int_cfg.intr_type = GPIO_INTR_DISABLE;
        err = gpio_config(&int_cfg);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "INT gpio_config failed: %s", esp_err_to_name(err));
            return err;
        }
    }

    return ESP_OK;
}
