// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once

#include <cstdint>

class Aw32001RegisterIo {
public:
    virtual ~Aw32001RegisterIo() = default;
    virtual int read(uint8_t reg, uint8_t* value) const = 0;
    virtual int write(uint8_t reg, uint8_t value) = 0;
};

class Aw32001RegisterPolicy {
public:
    static constexpr uint8_t kRegChargeVoltage = 0x04;
    static constexpr uint8_t kRegPowerPath = 0x06;
    static constexpr uint8_t kRegShippingDelay = 0x09;
    static constexpr uint8_t kRegShippingControl = 0x0c;

    static int setChargeVoltageMv(Aw32001RegisterIo& io, uint16_t voltage_mv);
    static int readChargeVoltageMv(const Aw32001RegisterIo& io, uint16_t* voltage_mv);
    static int setAndVerifyChargeVoltageMv(Aw32001RegisterIo& io, uint16_t voltage_mv);
    static int enterShippingMode(Aw32001RegisterIo& io);
    static int readShippingArmed(const Aw32001RegisterIo& io, bool* armed);

private:
    static int updateBits(Aw32001RegisterIo& io, uint8_t reg, uint8_t mask, uint8_t value);
};
