#include "tickey/ArduinoCompatibility.h"
// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once
#include "Buttons.h"
#include "gfx/lovyangfx_ttf_font.hpp"
#include <LovyanGFX.hpp>
#include "tickey/panel.h"
#include "nfc/St25DvDriver.h"
#include "power/Aw32001Charger.h"
#include "storage/ExternalFlash.h"

namespace tickey {
enum class Refresh : uint8_t { Fast, Quality };
struct Options {
    bool screen = true;
    bool nfc = true;
    bool power = true;
    // Opt-in for boards fitted with external NAND; never formats implicitly.
    bool storage = false;
};

/// Only draw after successful initialization. Keep the sprite geometry and palette intact.
class Screen {
public:
    Screen() = default;
    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;
    esp_err_t begin();
    // Canvas is portrait (480x720). Drawing is single-owner/task, as in LovyanGFX.
    LGFX_Sprite& canvas() { return canvas_; }
    /// Load a TTF from a mounted filesystem. Keep the file available while in use.
    esp_err_t font(const char* absoluteVfsPath, unsigned pixels = 24);
    /// Synchronous. Fast refresh needs one extra 345600-byte frame in PSRAM.
    esp_err_t refresh(Refresh mode = Refresh::Quality);
    esp_err_t sleep();
    bool ready() const { return handle_ != nullptr; }

private:
    LGFX_Sprite canvas_;
    tickey_panel_handle handle_ = nullptr;
};

/// The ST25DV acts as a tag. Writes replace the current NDEF message.
class Nfc {
public:
    esp_err_t begin();
    /// Requires https:// followed by at most 254 bytes.
    esp_err_t setUrl(const char* httpsUrl);
    esp_err_t clear() { return driver_.clearNdef(); }
    /// Read raw NDEF bytes into caller-owned storage. length receives the byte count.
    esp_err_t read(uint8_t* data, size_t capacity, size_t* length) {
        return driver_.readNdef(data, capacity, length);
    }
    /// Supply a writable buffer for the eight UID bytes.
    esp_err_t uid(uint8_t out[8]) { return driver_.readUid(out); }

private:
    St25DvDriver driver_;
};

class Power {
public:
    struct Battery {
        uint16_t millivolts = 0;
        uint8_t percent = 0;
    };
    esp_err_t begin();
    /// Sample calibrated millivolts and estimate percentage from voltage.
    /// If charging is active, pause it for settling (200 ms) and restore it after sampling.
    esp_err_t battery(Battery& out);
    esp_err_t status(Aw32001Charger::Status_t& out) { return charger_.readStatus(&out); }
    esp_err_t charging(bool enabled) { return charger_.setChargingEnabled(enabled); }

private:
    Aw32001Charger charger_;
    void* adc_ = nullptr;
    void* calibration_ = nullptr;
    int channel_ = -1;
};

/// Use the global Tickey from a single task. Peripheral operations may block.
class Device {
public:
    Device() = default;
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;
    /// Initializes the fault latch and buttons, then enabled modules. Stops at first error.
    esp_err_t begin(const Options& options = {});
    /// Poll every 5 to 10 ms, then consume the button events.
    void update() { buttons.update(); }
    /// Close files first. Syncs storage and powers down the display for timer sleep.
    /// Requires nonzero seconds. Returns only on failure.
    esp_err_t sleepFor(uint32_t seconds);
    Buttons buttons;
    Screen screen;
    Nfc nfc;
    Power power;
    ExternalFlash storage;
};
} // namespace tickey

extern tickey::Device Tickey;
