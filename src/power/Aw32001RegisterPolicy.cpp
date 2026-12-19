// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "power/Aw32001RegisterPolicy.h"

namespace {

constexpr uint16_t kChargeBaseMv = 3600;
constexpr uint16_t kChargeStepMv = 15;
constexpr uint8_t kChargeCodeMask = 0xfc;
constexpr uint8_t kShippingDelayMask = 0xc0;
constexpr uint8_t kShippingEnableMask = 0x04;
constexpr uint8_t kBatteryFetDisableMask = 0x20;

} // namespace

int Aw32001RegisterPolicy::updateBits(Aw32001RegisterIo& io, uint8_t reg, uint8_t mask,
                                      uint8_t value) {
    uint8_t current = 0;
    int result = io.read(reg, &current);
    if (result != 0) {
        return result;
    }
    const uint8_t next = static_cast<uint8_t>((current & ~mask) | (value & mask));
    return next == current ? 0 : io.write(reg, next);
}

int Aw32001RegisterPolicy::setChargeVoltageMv(Aw32001RegisterIo& io, uint16_t voltage_mv) {
    if (voltage_mv < kChargeBaseMv || (voltage_mv - kChargeBaseMv) % kChargeStepMv != 0) {
        return -1;
    }
    const uint16_t code = (voltage_mv - kChargeBaseMv) / kChargeStepMv;
    if (code > 0x3f) {
        return -1;
    }
    return updateBits(io, kRegChargeVoltage, kChargeCodeMask, static_cast<uint8_t>(code << 2));
}

int Aw32001RegisterPolicy::readChargeVoltageMv(const Aw32001RegisterIo& io, uint16_t* voltage_mv) {
    if (voltage_mv == nullptr) {
        return -1;
    }
    uint8_t raw = 0;
    const int result = io.read(kRegChargeVoltage, &raw);
    if (result != 0) {
        return result;
    }
    *voltage_mv =
        static_cast<uint16_t>(kChargeBaseMv + ((raw & kChargeCodeMask) >> 2) * kChargeStepMv);
    return 0;
}

int Aw32001RegisterPolicy::setAndVerifyChargeVoltageMv(Aw32001RegisterIo& io, uint16_t voltage_mv) {
    int result = setChargeVoltageMv(io, voltage_mv);
    if (result != 0) {
        return result;
    }
    uint16_t readback_mv = 0;
    result = readChargeVoltageMv(io, &readback_mv);
    if (result != 0) {
        return result;
    }
    return readback_mv == voltage_mv ? 0 : -1;
}

int Aw32001RegisterPolicy::enterShippingMode(Aw32001RegisterIo& io) {
    int result = updateBits(io, kRegShippingDelay, kShippingDelayMask, 0);
    if (result != 0) {
        return result;
    }
    result = updateBits(io, kRegShippingControl, kShippingEnableMask, kShippingEnableMask);
    if (result != 0) {
        return result;
    }
    return updateBits(io, kRegPowerPath, kBatteryFetDisableMask, kBatteryFetDisableMask);
}

int Aw32001RegisterPolicy::readShippingArmed(const Aw32001RegisterIo& io, bool* armed) {
    if (armed == nullptr) {
        return -1;
    }
    uint8_t delay = 0;
    uint8_t control = 0;
    uint8_t power_path = 0;
    int result = io.read(kRegShippingDelay, &delay);
    if (result == 0) {
        result = io.read(kRegShippingControl, &control);
    }
    if (result == 0) {
        result = io.read(kRegPowerPath, &power_path);
    }
    if (result != 0) {
        return result;
    }
    *armed = (delay & kShippingDelayMask) == 0 && (control & kShippingEnableMask) != 0 &&
             (power_path & kBatteryFetDisableMask) != 0;
    return 0;
}
