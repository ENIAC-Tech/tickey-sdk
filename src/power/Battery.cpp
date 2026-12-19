// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "Tickey.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "BatteryPolicy.h"

namespace {
constexpr int kBatteryPin = 7;
constexpr unsigned kSampleCount = 8;
constexpr unsigned kDividerRatio = 2;
constexpr unsigned kSettlingMs = 200;

// Only publish the ADC handles after calibration succeeds so the next call can retry.
esp_err_t initializeAdc(void*& unitHandle, void*& calibration, int& input) {
    adc_unit_t unit;
    adc_channel_t channel;
    auto error = adc_oneshot_io_to_channel(kBatteryPin, &unit, &channel);
    if (error != ESP_OK)
        return error;
    adc_oneshot_unit_init_cfg_t cfg = {};
    cfg.unit_id = unit;
    adc_oneshot_unit_handle_t adc;
    error = adc_oneshot_new_unit(&cfg, &adc);
    if (error != ESP_OK)
        return error;
    adc_oneshot_chan_cfg_t ch = {};
    ch.atten = ADC_ATTEN_DB_12;
    ch.bitwidth = ADC_BITWIDTH_DEFAULT;
    error = adc_oneshot_config_channel(adc, channel, &ch);
    if (error != ESP_OK) {
        adc_oneshot_del_unit(adc);
        return error;
    }
    adc_cali_handle_t cal = nullptr;
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    adc_cali_curve_fitting_config_t cc = {};
    cc.unit_id = unit;
    cc.chan = channel;
    cc.atten = ch.atten;
    cc.bitwidth = ch.bitwidth;
    error = adc_cali_create_scheme_curve_fitting(&cc, &cal);
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    adc_cali_line_fitting_config_t cc = {};
    cc.unit_id = unit;
    cc.atten = ch.atten;
    cc.bitwidth = ch.bitwidth;
    error = adc_cali_create_scheme_line_fitting(&cc, &cal);
#else
    error = ESP_ERR_NOT_SUPPORTED;
#endif
    if (error != ESP_OK) {
        adc_oneshot_del_unit(adc);
        return error;
    }

    unitHandle = adc;
    calibration = cal;
    input = static_cast<int>(channel);
    return ESP_OK;
}

esp_err_t sampleVoltage(adc_oneshot_unit_handle_t adc, adc_cali_handle_t calibration,
                        adc_channel_t channel, unsigned& millivolts) {
    uint32_t total = 0;
    for (unsigned i = 0; i < kSampleCount; ++i) {
        int raw = 0;
        int mv = 0;
        auto error = adc_oneshot_read(adc, channel, &raw);
        if (error == ESP_OK) {
            error = adc_cali_raw_to_voltage(calibration, raw, &mv);
        }
        if (error != ESP_OK) {
            return error;
        }
        total += static_cast<unsigned>(mv);
    }
    // Average at the ADC pin before reversing the board's 1:2 divider.
    millivolts = total / kSampleCount * kDividerRatio;
    return millivolts > 5000 ? ESP_ERR_INVALID_RESPONSE : ESP_OK;
}
} // namespace

esp_err_t tickey::Power::battery(Battery& out) {
    out = {};
    if (!adc_) {
        const auto error = initializeAdc(adc_, calibration_, channel_);
        if (error != ESP_OK) {
            return error;
        }
    }
    Aw32001Charger::Status_t status;
    auto error = charger_.readStatus(&status);
    if (error != ESP_OK) {
        return error;
    }
    const bool pause = status.power_good && status.charging_enabled;
    if (pause) {
        error = charger_.setChargingEnabled(false);
        if (error != ESP_OK) {
            return error;
        }
        vTaskDelay(pdMS_TO_TICKS(kSettlingMs));
    }

    unsigned mv = 0;
    error = sampleVoltage(static_cast<adc_oneshot_unit_handle_t>(adc_),
                          static_cast<adc_cali_handle_t>(calibration_),
                          static_cast<adc_channel_t>(channel_), mv);
    // Always attempt restoration, even if sampling failed. Report a failed restore first.
    if (pause) {
        const auto restore = charger_.setChargingEnabled(true);
        if (restore != ESP_OK) {
            return restore;
        }
    }
    if (error != ESP_OK) {
        return error;
    }
    out.millivolts = static_cast<uint16_t>(mv);
    out.percent = ticket::power::percentFromMillivolts(out.millivolts);
    return ESP_OK;
}
