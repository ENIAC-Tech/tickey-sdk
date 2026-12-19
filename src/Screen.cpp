// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "Tickey.h"
#include "FaultState.h"
#include "ui/SpectraPalette.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "freertos/semphr.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace {
constexpr int kWidth = 480;
constexpr int kHeight = 720;
constexpr size_t kFrameBytes = kWidth * kHeight;
std::mutex fontMutex;

// LovyanGFX probes four bytes to select a loader. FreeType then opens the VFS
// path directly, so this wrapper never has to buffer the entire font.
class FontHeader : public lgfx::DataWrapper {
public:
    uint8_t data[4]{};

    int read(uint8_t* out, uint32_t count) override {
        const size_t bytes = std::min<size_t>(count, sizeof(data) - position_);
        memcpy(out, data + position_, bytes);
        position_ += bytes;
        return static_cast<int>(bytes);
    }
    void skip(int32_t delta) override {
        const auto next = static_cast<int64_t>(position_) + delta;
        position_ = std::clamp<int64_t>(next, 0, sizeof(data));
    }
    bool seek(uint32_t offset) override {
        if (offset > sizeof(data)) {
            return false;
        }
        position_ = offset;
        return true;
    }
    int32_t tell() override { return static_cast<int32_t>(position_); }
    void close() override {}

private:
    size_t position_ = 0;
};
} // namespace

namespace tickey {

esp_err_t Screen::begin() {
    if (handle_ || detail::faultActive())
        return ESP_ERR_INVALID_STATE;
    canvas_.setColorDepth(8);
    canvas_.setPsram(true);
    if (!canvas_.createSprite(kHeight, kWidth))
        return ESP_ERR_NO_MEM;
    if (!canvas_.createPalette()) {
        canvas_.deleteSprite();
        return ESP_ERR_NO_MEM;
    }
    for (unsigned i = 0; i < 256; ++i) {
        const auto& c = Ui::spectraColor(i);
        canvas_.setPaletteColor(i, c.r, c.g, c.b);
    }
    canvas_.setRotation(1);
    canvas_.fillScreen(Ui::spectraWhiteIndex(Ui::SpectraPaletteKind::ColorQual));
    tickey_panel_config c = {TICKEY_PANEL_ABI_VERSION,
                             sizeof(c),
                             (ESP_IDF_VERSION_MAJOR << 16) | ESP_IDF_VERSION_MINOR,
                             configTICK_RATE_HZ,
                             sizeof(StaticSemaphore_t),
                             detail::faultActive,
                             detail::parkFault};
    auto error = tickey_panel_create(&c, &handle_);
    if (error == ESP_OK)
        error = tickey_panel_begin(handle_);
    if (error != ESP_OK) {
        if (handle_)
            tickey_panel_destroy(handle_);
        handle_ = nullptr;
        canvas_.deleteSprite();
    }
    return error;
}

esp_err_t Screen::font(const char* path, unsigned pixels) {
    if (!handle_)
        return ESP_ERR_INVALID_STATE;
    if (!path || path[0] != '/' || strlen(path) >= 260 || pixels == 0 || pixels > 256)
        return ESP_ERR_INVALID_ARG;
    std::lock_guard<std::mutex> lock(fontMutex);
    FILE* file = fopen(path, "rb");
    if (!file)
        return ESP_ERR_NOT_FOUND;
    FontHeader header;
    const auto size = fread(header.data, 1, sizeof(header.data), file);
    fclose(file);
    if (size != sizeof(header.data))
        return ESP_ERR_INVALID_SIZE;
    lgfx::TTFfont::setNextFontPath(path);
    bool ok = canvas_.loadFont(&header);
    lgfx::TTFfont::setNextFontPath(nullptr);
    if (!ok)
        return ESP_FAIL;
    if (!canvas_.getFont() || canvas_.getFont()->getType() != lgfx::IFont::font_type_t::ft_ttf) {
        canvas_.unloadFont();
        return ESP_ERR_NOT_SUPPORTED;
    }
    size_t count = 0;
    auto* candidates = Ui::spectraCandidateIndexes(Ui::SpectraPaletteKind::ColorQual, &count);
    static_cast<const lgfx::TTFfont*>(canvas_.getFont())
        ->setIndexedPaletteCandidates(candidates, count);
    canvas_.setTextSize(float(pixels) / lgfx::TTFfont::basePixelSize());
    return ESP_OK;
}

esp_err_t Screen::refresh(Refresh mode) {
    if (!handle_)
        return ESP_ERR_INVALID_STATE;
    // LovyanGFX includes the palette flag in the reported depth.
    if (!canvas_.getBuffer() || canvas_.width() != kWidth || canvas_.height() != kHeight ||
        canvas_.getColorDepth() != lgfx::color_depth_t::palette_8bit || !canvas_.hasPalette())
        return ESP_ERR_INVALID_SIZE;
    // Canvas always uses the quality palette; remap a temporary frame for fast refresh.
    auto* data = static_cast<uint8_t*>(canvas_.getBuffer());
    if (mode == Refresh::Quality)
        return tickey_panel_present(handle_, data, kFrameBytes, TICKEY_COLOR_QUALITY);
    if (mode != Refresh::Fast)
        return ESP_ERR_INVALID_ARG;
    auto* converted =
        static_cast<uint8_t*>(heap_caps_malloc(kFrameBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!converted)
        return ESP_ERR_NO_MEM;
    const uint8_t* lut =
        Ui::spectraRemapLut(Ui::SpectraPaletteKind::ColorQual, Ui::SpectraPaletteKind::ColorFast);
    for (size_t i = 0; i < kFrameBytes; ++i)
        converted[i] = lut[data[i]];
    auto error = tickey_panel_present(handle_, converted, kFrameBytes, TICKEY_COLOR_FAST);
    heap_caps_free(converted);
    return error;
}

esp_err_t Screen::sleep() {
    return handle_ ? tickey_panel_sleep(handle_) : ESP_OK;
}

} // namespace tickey
