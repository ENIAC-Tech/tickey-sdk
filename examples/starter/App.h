// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once

#include <Tickey.h>

namespace starter {

class App {
public:
    esp_err_t begin() {
        tickey::Options options;
        options.nfc = false;
        options.power = false;
        options.storage = false;
        const auto error = Tickey.begin(options);
        if (error != ESP_OK) {
            return error;
        }

        drawLayout();
        return drawCount(tickey::Refresh::Quality);
    }

    esp_err_t update() {
        Tickey.update();
        const auto& buttons = Tickey.buttons;
        const int change = static_cast<int>(buttons.pressed(tickey::Key::Up)) -
                           static_cast<int>(buttons.pressed(tickey::Key::Down));
        const int next = buttons.pressed(tickey::Key::Back) ? 0 : count_ + change;
        if (next < 0 || next > 99 || next == count_) {
            return ESP_OK;
        }

        count_ = next;
        return drawCount(tickey::Refresh::Fast);
    }

private:
    // These are indexes into the SDK's screen palette.
    static constexpr uint8_t kInk = 3;
    static constexpr uint8_t kBlue = 24;
    static constexpr uint8_t kPaper = 11;
    static constexpr int kCountCenterY = 278;
    int count_ = 0;

    static void drawLayout() {
        auto& canvas = Tickey.screen.canvas();
        canvas.fillScreen(kPaper);
        canvas.setTextDatum(lgfx::textdatum::top_left);
        canvas.setTextSize(5);
        canvas.setTextColor(kInk);
        canvas.drawString("Counter", 32, 42);
        canvas.fillRect(32, 104, 416, 4, kBlue);
        canvas.drawRoundRect(32, 140, 416, 276, 16, kBlue);

        drawKeyRow(474, "UP", "+1");
        canvas.drawFastHLine(32, 510, 416, kInk);
        drawKeyRow(546, "DOWN", "-1");
        canvas.drawFastHLine(32, 582, 416, kInk);
        drawKeyRow(618, "BACK", "Reset");
    }

    static void drawKeyRow(int y, const char* key, const char* action) {
        auto& canvas = Tickey.screen.canvas();
        canvas.setTextSize(3);
        canvas.setTextDatum(lgfx::textdatum::middle_left);
        canvas.setTextColor(kBlue);
        canvas.drawString(key, 48, y);
        canvas.setTextDatum(lgfx::textdatum::middle_right);
        canvas.setTextColor(kInk);
        canvas.drawString(action, 432, y);
    }

    esp_err_t drawCount(tickey::Refresh mode) const {
        const char digits[] = {
            static_cast<char>('0' + count_ / 10),
            static_cast<char>('0' + count_ % 10),
            '\0',
        };
        auto& canvas = Tickey.screen.canvas();
        canvas.fillRect(112, 194, 256, 168, kPaper);
        canvas.setTextSize(16);
        canvas.setTextDatum(lgfx::textdatum::middle_center);
        canvas.setTextColor(kInk);
        canvas.drawString(digits, 240, kCountCenterY);
        return Tickey.screen.refresh(mode);
    }
};

} // namespace starter
