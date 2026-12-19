// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once
#include "InputTest.h"
#include <initializer_list>

namespace factory {
// Canvas values are indexes into the TICKEY quality palette, including for Fast.
constexpr uint8_t paper = 11, ink = 3, blue = 24, red = 39, green = 51, yellow = 60;

inline void line(int x, int y, const char* value, int size = 3, uint8_t color = ink) {
    auto& c = Tickey.screen.canvas();
    c.setFont(&fonts::Font0);
    c.setTextSize(size);
    c.setTextColor(color);
    c.setCursor(x, y);
    c.print(value);
}

inline void page(const char* title, const char* subtitle) {
    auto& c = Tickey.screen.canvas();
    c.setTextWrap(false);
    c.fillScreen(paper);
    c.drawRect(0, 0, 480, 720, ink);
    c.fillRect(20, 22, 10, 23, red);
    line(42, 26, "TICKEY   /   FACTORY TEST", 2, blue);
    line(20, 68, title, 4);
    c.setFont(&fonts::efontCN_24);
    c.setTextColor(ink);
    c.setTextSize(1);
    c.setCursor(20, 117);
    c.print(subtitle);
    c.fillRect(20, 157, 440, 3, ink);
}

inline void fontSample() {
    auto& c = Tickey.screen.canvas();
    if (Tickey.storage.mounted()) {
        const auto error = Tickey.screen.font("/galleryfs/TEST.TTF", 24);
        if (check(Typeface, error, ESP_ERR_NOT_FOUND)) {
            c.setTextColor(ink);
            c.setCursor(20, 458);
            c.print("TrueType  Aa 012345");
            c.unloadFont();
            return;
        }
    }
    line(20, 458, "GLCD  Aa 012345", 3);
}

inline void pattern(bool fast) {
    auto& c = Tickey.screen.canvas();
    page(fast ? "02  FAST" : "01  QUALITY",
         fast ? "快速刷新   检查反向色条和细线" : "高清刷新   检查色条、边框和文字");
    const uint8_t bars[] = {ink, blue, green, yellow, red, paper};
    for (int i = 0; i < 6; ++i) c.fillRect(24 + 72*i, 193, 72, 135, bars[fast ? 5-i : i]);
    c.drawRect(23, 192, 434, 137, ink);
    for (int i = 0; i < 54; ++i) {
        c.fillRect(24 + i*8, 345, fast ? 5 : 2, 48, ink);
    }
    line(20, 414, fast ? "W   R   Y   G   B   K" : "K   B   G   Y   R   W");
    if (!fast) fontSample();
    else line(20, 458, "FAST  480 x 720");
    line(20, 537, "UP     Looks correct");
    line(20, 585, "DOWN   Image defect");
    line(20, 633, "BACK   Skip", 3, blue);
    line(20, 684, "60 s after refresh", 2);
}

inline bool show(tickey::Refresh mode = tickey::Refresh::Fast) {
    if (!Tickey.screen.ready()) return false;
    const auto err = Tickey.screen.refresh(mode);
    if (err != ESP_OK) return check(Panel, err);
    return true;
}

inline void displayTests() {
    if (!Tickey.screen.ready()) return;
    for (Item item : {Quality, Fast}) {
        pattern(item == Fast);
        const auto mode = item == Fast ? tickey::Refresh::Fast : tickey::Refresh::Quality;
        logf("Refreshing %s", labels[item]);
        record(item, show(mode) ? inspectImage() : Result::Fail);
    }
}

inline void keysPage() {
    if (!Tickey.screen.ready()) return;
    page("03  BUTTONS", "请依次按下并松开三个按键");
    line(24, 219, "1   BACK", 4);
    line(24, 314, "2   UP", 4);
    line(24, 409, "3   DOWN", 4);
    line(24, 553, "Press and release");
    line(24, 595, "each key once.");
    line(24, 680, "45 s   /   Any order", 2, blue);
    show();
}

inline void extrasPage() {
    if (!Tickey.screen.ready()) return;
    page("04  OPTIONAL", "长按上键两秒才会执行写入测试");
    line(20, 202, "HOLD UP   2 seconds");
    line(20, 249, "Empty NFC tag only", 2);
    line(20, 285, "Temporary NAND file", 2);
    line(20, 321, "Charging off and back on", 2);
    line(20, 357, "5 s sleep and wake", 2);
    line(20, 444, "DOWN   Sleep only");
    line(20, 533, "BACK   Finish", 3, blue);
    line(20, 682, "45 s timeout skips optional tests", 2);
    show();
}

inline void summaryPage() {
    if (!Tickey.screen.ready()) return;
    page(verdict(), "检测结果   详细信息见串口");
    for (int i = 0; i < Count; ++i) {
        const auto result = report.results[i];
        const int y = 182 + 28*i;
        line(22, y, labels[i], 2);
        line(370, y, text(result), 2, result == Result::Fail ? red :
             result == Result::Pass ? green : blue);
    }
    line(22, 680, "Reset to run again", 2);
    show();
}
} // namespace factory
