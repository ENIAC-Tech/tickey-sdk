// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once

#include <Tickey.h>

#include "Report.h"

namespace factory {

inline esp_err_t verifyChargingEnabled(bool enabled) {
    Aw32001Charger::Status_t status;
    const auto error = Tickey.power.status(status);
    if (error != ESP_OK) {
        return error;
    }
    return enabled == status.charging_enabled ? ESP_OK : ESP_ERR_INVALID_RESPONSE;
}

inline esp_err_t restoreCharging(bool enabled) {
    const auto changed = Tickey.power.charging(enabled);
    const auto verified = verifyChargingEnabled(enabled);
    if (changed != ESP_OK || verified != ESP_OK) {
        logf("Charger restore failed (write %s, verify %s)",
             esp_err_to_name(changed), esp_err_to_name(verified));
        return changed != ESP_OK ? changed : verified;
    }
    logf("Charger enable state restored and verified");
    return ESP_OK;
}

inline esp_err_t powerRead() {
    Aw32001Charger::Status_t before;
    const auto statusError = Tickey.power.status(before);
    if (statusError != ESP_OK) {
        return statusError;
    }

    logf("Charger %s, charging %s, input power %s, status 0x%02X, fault 0x%02X, watchdog fault %s",
         Aw32001Charger::chargeStatusName(before.charge_status),
         before.charging_enabled ? "enabled" : "disabled", before.power_good ? "good" : "absent",
         static_cast<unsigned>(before.system_status), static_cast<unsigned>(before.fault),
         before.watchdog_fault ? "yes" : "no");
    tickey::Power::Battery battery;
    const auto sampled = Tickey.power.battery(battery);
    if (sampled == ESP_OK) {
        logf("Battery %u mV, %u%%", static_cast<unsigned>(battery.millivolts),
             static_cast<unsigned>(battery.percent));
    }

    // The battery API may briefly pause charging on a powered board.
    const auto verified = verifyChargingEnabled(before.charging_enabled);
    if (verified != ESP_OK) {
        logf("Charger state verification after battery read failed (%s)", esp_err_to_name(verified));
        const auto restored = restoreCharging(before.charging_enabled);
        return restored != ESP_OK ? restored : verified;
    }
    logf("Charger enable state verified after battery read");
    if (sampled != ESP_OK) return sampled;

    // A working ADC can return a value even when the battery is disconnected.
    if (battery.millivolts < 3300 || battery.millivolts > 4300) {
        logf("Battery outside the test range (3300 to 4300 mV)");
        return ESP_ERR_INVALID_RESPONSE;
    }
    return ESP_OK;
}

inline esp_err_t chargeLoopback() {
    Aw32001Charger::Status_t before;
    auto result = Tickey.power.status(before);
    if (result != ESP_OK) {
        return result;
    }
    if (!before.charging_enabled) {
        logf("Charge write check requires charging initially enabled");
        return ESP_ERR_NOT_SUPPORTED;
    }

    result = Tickey.power.charging(false);
    if (result == ESP_OK) {
        result = verifyChargingEnabled(false);
        if (result == ESP_OK) {
            logf("Charger disabled state verified");
        }
    }
    const auto restored = restoreCharging(true);
    if (restored != ESP_OK && result != ESP_OK) {
        logf("Charger disable check also failed (%s)", esp_err_to_name(result));
    }
    return restored != ESP_OK ? restored : result;
}

} // namespace factory
