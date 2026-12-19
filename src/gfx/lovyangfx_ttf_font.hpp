// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once

#ifndef LGFX_TTFFONT_HPP_
#define LGFX_TTFFONT_HPP_

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include <lgfx/v1/LGFXBase.hpp>

namespace lgfx {
inline namespace v1 {

// The adapter must be included before LovyanGFX in both the application and
// the translation unit that constructs fonts. See the build rules for LGFXBase.cpp.
struct TTFfont : public RunTimeFont {
    struct CacheStats {
        std::size_t glyphRequests = 0;
        std::size_t glyphCacheHits = 0;
        std::size_t glyphRenderLoads = 0;
        std::size_t missingGlyphs = 0;
        std::size_t glyphCacheEvictions = 0;
        std::size_t glyphCacheEntries = 0;
        std::size_t glyphCacheBytes = 0;
        std::size_t metricRequests = 0;
        std::size_t metricCacheHits = 0;
        std::size_t metricLoads = 0;
        std::size_t metricCacheEvictions = 0;
        std::size_t metricCacheEntries = 0;
    };

    TTFfont() = default;
    ~TTFfont() override;

    font_type_t getType(void) const override { return ft_ttf; }
    bool loadFont(DataWrapper* data) override;
    bool unloadFont(void) override;
    void getDefaultMetric(FontMetrics* metrics) const override;
    bool updateFontMetric(FontMetrics* metrics, uint16_t uniCode) const override;
    size_t drawChar(LGFXBase* gfx, int32_t x, int32_t y, uint16_t c, const TextStyle* style,
                    FontMetrics* metrics, int32_t& filled_x) const override;
    static void resetCacheStats();
    static CacheStats cacheStats();
    static bool runtimeFreeTypeVersion(int* major, int* minor, int* patch);
    // One-shot path for the next load. Screen::font serializes this handoff.
    static void setNextFontPath(const char* path);
    static void setCacheLimits(std::size_t glyph_cache_bytes, std::size_t metric_cache_entries);
    static void resetCacheLimits();
    static constexpr int basePixelSize() { return kBasePixelSize; }
    bool matchesSourcePath(const char* path) const;
    bool supportsText(const char* utf8) const;
    void setIndexedPaletteCandidates(const uint8_t* indexes, std::size_t count) const;

private:
    static constexpr int kBasePixelSize = 16;
    // Runtime canvases are short-lived. Keep cache pressure bounded instead of
    // reserving a large fraction of internal DRAM for one rendered frame.
    static constexpr std::size_t kDefaultGlyphCacheByteLimit = 32 * 1024;
    static constexpr std::size_t kDefaultGlyphCacheEntryLimit = 128;
    static constexpr std::size_t kDefaultMetricCacheEntryLimit = 128;
    static constexpr std::size_t kMaxIndexedPaletteCandidates = 64;

    struct CachedGlyph {
        int width = 0;
        int rows = 0;
        int bitmapLeft = 0;
        int bitmapTop = 0;
        // Four coverage levels packed at two bits per source pixel.
        std::vector<uint8_t> coverage2bpp;
        std::size_t useCount = 0;
        std::uint64_t lastUseTick = 0;
    };

    struct CachedMetric {
        FontMetrics metrics;
        std::size_t useCount = 0;
        std::uint64_t lastUseTick = 0;
    };

    struct AtomicCacheStats {
        std::atomic<std::size_t> glyphRequests{0};
        std::atomic<std::size_t> glyphCacheHits{0};
        std::atomic<std::size_t> glyphRenderLoads{0};
        std::atomic<std::size_t> missingGlyphs{0};
        std::atomic<std::size_t> glyphCacheEvictions{0};
        std::atomic<std::size_t> glyphCacheEntries{0};
        std::atomic<std::size_t> glyphCacheBytes{0};
        std::atomic<std::size_t> metricRequests{0};
        std::atomic<std::size_t> metricCacheHits{0};
        std::atomic<std::size_t> metricLoads{0};
        std::atomic<std::size_t> metricCacheEvictions{0};
        std::atomic<std::size_t> metricCacheEntries{0};
    };

    bool setPixelSize(int pixel_size) const;
    int scaledBaseMetric(int value, float scale) const;
    void clearCaches() const;
    uint64_t glyphCacheKey(uint16_t uniCode, int pixel_size) const;
    void noteGlyphCacheState() const;
    void noteMetricCacheState() const;
    void evictGlyphCacheFor(std::size_t incoming_bytes) const;
    void evictMetricCacheIfNeeded() const;
    CachedGlyph* findCachedGlyph(uint16_t uniCode, int pixel_size) const;
    const CachedGlyph* loadCachedGlyph(uint16_t uniCode, int pixel_size) const;
    bool findCachedMetric(FontMetrics* metrics, uint16_t uniCode) const;
    bool storeCachedMetric(const FontMetrics& metrics, uint16_t uniCode) const;

    mutable int _active_pixel_size = 0;
    mutable std::uint64_t _cache_tick = 0;
    mutable std::size_t _glyph_cache_bytes = 0;
    mutable std::unordered_map<uint64_t, CachedGlyph> _glyph_cache;
    mutable std::unordered_map<uint16_t, CachedMetric> _metric_cache;
    mutable uint8_t _indexed_palette_candidates[kMaxIndexedPaletteCandidates] = {};
    mutable std::size_t _indexed_palette_candidate_count = 0;
    void* _library = nullptr;
    void* _face = nullptr;
    void* _stream = nullptr;
    char _source_path[260] = {};
    static char _next_font_path[260];
    static AtomicCacheStats _cache_stats;
    static std::size_t _glyph_cache_byte_limit;
    static std::size_t _metric_cache_entry_limit;
};

} // namespace v1
} // namespace lgfx

#endif // LGFX_TTFFONT_HPP_
