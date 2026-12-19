// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "lovyangfx_ttf_font.hpp"

#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <utility>

#include "esp_heap_caps.h"

namespace {

uint32_t blendRgb888(uint32_t foreground, uint32_t background, uint8_t alpha) {
    const uint32_t inv = 255U - alpha;
    const uint32_t fr = (foreground >> 16) & 0xFFU;
    const uint32_t fg = (foreground >> 8) & 0xFFU;
    const uint32_t fb = foreground & 0xFFU;
    const uint32_t br = (background >> 16) & 0xFFU;
    const uint32_t bg = (background >> 8) & 0xFFU;
    const uint32_t bb = background & 0xFFU;

    const uint32_t r = (fr * alpha + br * inv + 127U) / 255U;
    const uint32_t g = (fg * alpha + bg * inv + 127U) / 255U;
    const uint32_t b = (fb * alpha + bb * inv + 127U) / 255U;
    return (r << 16) | (g << 8) | b;
}

uint32_t rgb888(const lgfx::bgr888_t& color) {
    return (static_cast<uint32_t>(color.R8()) << 16) | (static_cast<uint32_t>(color.G8()) << 8) |
           static_cast<uint32_t>(color.B8());
}

uint32_t rgbDistanceSquared(uint32_t lhs, uint32_t rhs) {
    const int32_t dr =
        static_cast<int32_t>((lhs >> 16) & 0xFFU) - static_cast<int32_t>((rhs >> 16) & 0xFFU);
    const int32_t dg =
        static_cast<int32_t>((lhs >> 8) & 0xFFU) - static_cast<int32_t>((rhs >> 8) & 0xFFU);
    const int32_t db = static_cast<int32_t>(lhs & 0xFFU) - static_cast<int32_t>(rhs & 0xFFU);
    return static_cast<uint32_t>(dr * dr + dg * dg + db * db);
}

int ceil26Dot6(FT_Pos value) {
    return static_cast<int>((value + 63) >> 6);
}

int round26Dot6(FT_Pos value) {
    return static_cast<int>((value + 32) >> 6);
}

unsigned long readFontStream(FT_Stream stream, unsigned long offset, unsigned char* buffer,
                             unsigned long count) {
    if (stream == nullptr || stream->descriptor.pointer == nullptr) {
        return 0;
    }
    auto* data = static_cast<lgfx::DataWrapper*>(stream->descriptor.pointer);
    if (count == 0) {
        stream->pos = offset;
        return 0;
    }
    if (buffer == nullptr) {
        return 0;
    }
    data->seek(static_cast<uint32_t>(offset));
    const int actual = data->read(buffer, static_cast<uint32_t>(count));
    if (actual <= 0) {
        return 0;
    }
    stream->pos = offset + static_cast<unsigned long>(actual);
    return static_cast<unsigned long>(actual);
}

void closeFontStream(FT_Stream stream) {
    (void)stream;
}

bool measureDataSize(lgfx::DataWrapper* data, std::size_t* out) {
    if (data == nullptr || out == nullptr) {
        return false;
    }
    data->seek(0);
    uint8_t buffer[512];
    std::size_t total = 0;
    for (;;) {
        const int read = data->read(buffer, sizeof(buffer));
        if (read < 0) {
            data->seek(0);
            return false;
        }
        if (read == 0) {
            break;
        }
        total += static_cast<std::size_t>(read);
        if (read < static_cast<int>(sizeof(buffer))) {
            break;
        }
    }
    data->seek(0);
    *out = total;
    return total > 0;
}

bool decodeUtf8Codepoint(const char** cursor, uint32_t* codepoint) {
    if (cursor == nullptr || *cursor == nullptr || codepoint == nullptr) {
        return false;
    }
    const auto* bytes = reinterpret_cast<const uint8_t*>(*cursor);
    const uint8_t lead = bytes[0];
    if (lead == 0) {
        return false;
    }
    if (lead < 0x80U) {
        *codepoint = lead;
        *cursor += 1;
        return true;
    }

    int continuation_count = 0;
    uint32_t value = 0;
    uint32_t minimum = 0;
    if ((lead & 0xE0U) == 0xC0U) {
        continuation_count = 1;
        value = lead & 0x1FU;
        minimum = 0x80U;
    } else if ((lead & 0xF0U) == 0xE0U) {
        continuation_count = 2;
        value = lead & 0x0FU;
        minimum = 0x800U;
    } else if ((lead & 0xF8U) == 0xF0U) {
        continuation_count = 3;
        value = lead & 0x07U;
        minimum = 0x10000U;
    } else {
        return false;
    }
    for (int index = 1; index <= continuation_count; ++index) {
        const uint8_t next = bytes[index];
        if (next == 0 || (next & 0xC0U) != 0x80U) {
            return false;
        }
        value = (value << 6) | (next & 0x3FU);
    }
    if (value < minimum || value > 0x10FFFFU || (value >= 0xD800U && value <= 0xDFFFU)) {
        return false;
    }
    *codepoint = value;
    *cursor += continuation_count + 1;
    return true;
}

uint8_t quantizeCoverage(uint8_t alpha) {
    return static_cast<uint8_t>((static_cast<uint16_t>(alpha) * 3U + 127U) / 255U);
}

uint8_t unpackCoverage(const std::vector<uint8_t>& packed, std::size_t pixel_index) {
    const std::size_t byte_index = pixel_index >> 2U;
    if (byte_index >= packed.size()) {
        return 0;
    }
    const unsigned shift = static_cast<unsigned>((pixel_index & 3U) * 2U);
    const uint8_t level = static_cast<uint8_t>((packed[byte_index] >> shift) & 3U);
    return static_cast<uint8_t>(level * 85U);
}

} // namespace

namespace lgfx {
inline namespace v1 {

TTFfont::AtomicCacheStats TTFfont::_cache_stats;
char TTFfont::_next_font_path[260] = {};
std::size_t TTFfont::_glyph_cache_byte_limit = TTFfont::kDefaultGlyphCacheByteLimit;
std::size_t TTFfont::_metric_cache_entry_limit = TTFfont::kDefaultMetricCacheEntryLimit;

TTFfont::~TTFfont() {
    unloadFont();
}

void TTFfont::resetCacheStats() {
    _cache_stats.glyphRequests.store(0, std::memory_order_relaxed);
    _cache_stats.glyphCacheHits.store(0, std::memory_order_relaxed);
    _cache_stats.glyphRenderLoads.store(0, std::memory_order_relaxed);
    _cache_stats.missingGlyphs.store(0, std::memory_order_relaxed);
    _cache_stats.glyphCacheEvictions.store(0, std::memory_order_relaxed);
    _cache_stats.glyphCacheEntries.store(0, std::memory_order_relaxed);
    _cache_stats.glyphCacheBytes.store(0, std::memory_order_relaxed);
    _cache_stats.metricRequests.store(0, std::memory_order_relaxed);
    _cache_stats.metricCacheHits.store(0, std::memory_order_relaxed);
    _cache_stats.metricLoads.store(0, std::memory_order_relaxed);
    _cache_stats.metricCacheEvictions.store(0, std::memory_order_relaxed);
    _cache_stats.metricCacheEntries.store(0, std::memory_order_relaxed);
}

TTFfont::CacheStats TTFfont::cacheStats() {
    CacheStats stats;
    stats.glyphRequests = _cache_stats.glyphRequests.load(std::memory_order_relaxed);
    stats.glyphCacheHits = _cache_stats.glyphCacheHits.load(std::memory_order_relaxed);
    stats.glyphRenderLoads = _cache_stats.glyphRenderLoads.load(std::memory_order_relaxed);
    stats.missingGlyphs = _cache_stats.missingGlyphs.load(std::memory_order_relaxed);
    stats.glyphCacheEvictions = _cache_stats.glyphCacheEvictions.load(std::memory_order_relaxed);
    stats.glyphCacheEntries = _cache_stats.glyphCacheEntries.load(std::memory_order_relaxed);
    stats.glyphCacheBytes = _cache_stats.glyphCacheBytes.load(std::memory_order_relaxed);
    stats.metricRequests = _cache_stats.metricRequests.load(std::memory_order_relaxed);
    stats.metricCacheHits = _cache_stats.metricCacheHits.load(std::memory_order_relaxed);
    stats.metricLoads = _cache_stats.metricLoads.load(std::memory_order_relaxed);
    stats.metricCacheEvictions = _cache_stats.metricCacheEvictions.load(std::memory_order_relaxed);
    stats.metricCacheEntries = _cache_stats.metricCacheEntries.load(std::memory_order_relaxed);
    return stats;
}

bool TTFfont::runtimeFreeTypeVersion(int* major, int* minor, int* patch) {
    if (major == nullptr || minor == nullptr || patch == nullptr) {
        return false;
    }
    FT_Library library = nullptr;
    if (FT_Init_FreeType(&library) != 0) {
        return false;
    }
    FT_Library_Version(library, major, minor, patch);
    FT_Done_FreeType(library);
    return true;
}

void TTFfont::setNextFontPath(const char* path) {
    _next_font_path[0] = '\0';
    if (path == nullptr || path[0] == '\0') {
        return;
    }
    const std::size_t len = std::min(std::strlen(path), sizeof(_next_font_path) - 1);
    std::memcpy(_next_font_path, path, len);
    _next_font_path[len] = '\0';
}

void TTFfont::setCacheLimits(std::size_t glyph_cache_bytes, std::size_t metric_cache_entries) {
    _glyph_cache_byte_limit = std::max<std::size_t>(1, glyph_cache_bytes);
    _metric_cache_entry_limit = std::max<std::size_t>(1, metric_cache_entries);
}

void TTFfont::resetCacheLimits() {
    _glyph_cache_byte_limit = kDefaultGlyphCacheByteLimit;
    _metric_cache_entry_limit = kDefaultMetricCacheEntryLimit;
}

bool TTFfont::matchesSourcePath(const char* path) const {
    return _fontLoaded && path != nullptr && path[0] != '\0' &&
           std::strcmp(_source_path, path) == 0;
}

bool TTFfont::supportsText(const char* utf8) const {
    if (_face == nullptr || utf8 == nullptr) {
        return false;
    }
    const char* cursor = utf8;
    while (*cursor != '\0') {
        uint32_t codepoint = 0;
        if (!decodeUtf8Codepoint(&cursor, &codepoint) || codepoint > 0xFFFFU) {
            return false;
        }
        if (codepoint == '\r' || codepoint == '\n' || codepoint == '\t') {
            continue;
        }
        if (FT_Get_Char_Index(static_cast<FT_Face>(_face), codepoint) == 0) {
            return false;
        }
    }
    return true;
}

void TTFfont::setIndexedPaletteCandidates(const uint8_t* indexes, std::size_t count) const {
    _indexed_palette_candidate_count = 0;
    if (indexes == nullptr || count == 0) {
        return;
    }
    count = std::min(count, std::size(_indexed_palette_candidates));
    std::memcpy(_indexed_palette_candidates, indexes, count);
    _indexed_palette_candidate_count = count;
}

bool TTFfont::loadFont(DataWrapper* data) {
    unloadFont();
    if (data == nullptr) {
        return false;
    }

    char font_path[sizeof(_next_font_path)] = {};
    const std::size_t font_path_len = std::min(std::strlen(_next_font_path), sizeof(font_path) - 1);
    std::memcpy(font_path, _next_font_path, font_path_len);
    font_path[font_path_len] = '\0';
    _next_font_path[0] = '\0';

    FT_Library library = nullptr;
    if (FT_Init_FreeType(&library) != 0) {
        unloadFont();
        return false;
    }
    _library = library;

    FT_Face face = nullptr;
    FT_Open_Args args = {};
    if (font_path[0] != '\0') {
        args.flags = FT_OPEN_PATHNAME;
        args.pathname = font_path;
        data->close();
    } else {
        std::size_t font_size = 0;
        if (!measureDataSize(data, &font_size)) {
            unloadFont();
            return false;
        }
        _fontData = data;
        auto* stream =
            static_cast<FT_Stream>(heap_caps_calloc(1, sizeof(FT_StreamRec), MALLOC_CAP_8BIT));
        if (stream == nullptr) {
            unloadFont();
            return false;
        }
        stream->size = static_cast<unsigned long>(font_size);
        stream->pos = 0;
        stream->descriptor.pointer = data;
        stream->read = readFontStream;
        stream->close = closeFontStream;
        _stream = stream;
        args.flags = FT_OPEN_STREAM;
        args.stream = stream;
    }
    if (FT_Open_Face(library, &args, 0, &face) != 0) {
        unloadFont();
        return false;
    }
    _face = face;

    if (!setPixelSize(kBasePixelSize)) {
        unloadFont();
        return false;
    }

    if (font_path[0] != '\0') {
        const std::size_t source_path_len =
            std::min(std::strlen(font_path), sizeof(_source_path) - 1);
        std::memcpy(_source_path, font_path, source_path_len);
        _source_path[source_path_len] = '\0';
    }
    _fontLoaded = true;
    return true;
}

bool TTFfont::unloadFont(void) {
    clearCaches();
    if (_face != nullptr) {
        FT_Done_Face(static_cast<FT_Face>(_face));
        _face = nullptr;
    }
    if (_library != nullptr) {
        FT_Done_FreeType(static_cast<FT_Library>(_library));
        _library = nullptr;
    }
    if (_stream != nullptr) {
        heap_caps_free(_stream);
        _stream = nullptr;
    }
    _active_pixel_size = 0;
    _source_path[0] = '\0';
    _fontLoaded = false;

    if (_fontData != nullptr) {
        _fontData->preRead();
        _fontData->close();
        _fontData->postRead();
    }
    _fontData = nullptr;
    return true;
}

void TTFfont::clearCaches() const {
    _glyph_cache.clear();
    _metric_cache.clear();
    _glyph_cache_bytes = 0;
    _cache_tick = 0;
    noteGlyphCacheState();
    noteMetricCacheState();
}

bool TTFfont::setPixelSize(int pixel_size) const {
    if (_face == nullptr || pixel_size <= 0) {
        return false;
    }
    if (_active_pixel_size == pixel_size) {
        return true;
    }

    if (FT_Set_Pixel_Sizes(static_cast<FT_Face>(_face), 0, pixel_size) != 0) {
        return false;
    }
    _active_pixel_size = pixel_size;
    return true;
}

int TTFfont::scaledBaseMetric(int value, float scale) const {
    return static_cast<int>(std::lround(static_cast<float>(value) * scale));
}

uint64_t TTFfont::glyphCacheKey(uint16_t uniCode, int pixel_size) const {
    return (static_cast<uint64_t>(static_cast<uint32_t>(pixel_size)) << 32) |
           static_cast<uint64_t>(uniCode);
}

void TTFfont::noteGlyphCacheState() const {
    _cache_stats.glyphCacheEntries.store(_glyph_cache.size(), std::memory_order_relaxed);
    _cache_stats.glyphCacheBytes.store(_glyph_cache_bytes, std::memory_order_relaxed);
}

void TTFfont::noteMetricCacheState() const {
    _cache_stats.metricCacheEntries.store(_metric_cache.size(), std::memory_order_relaxed);
}

void TTFfont::evictGlyphCacheFor(std::size_t incoming_bytes) const {
    while (!_glyph_cache.empty() &&
           (_glyph_cache_bytes + incoming_bytes > _glyph_cache_byte_limit ||
            _glyph_cache.size() >= kDefaultGlyphCacheEntryLimit)) {
        auto victim = _glyph_cache.begin();
        for (auto it = std::next(_glyph_cache.begin()); it != _glyph_cache.end(); ++it) {
            if (it->second.useCount < victim->second.useCount ||
                (it->second.useCount == victim->second.useCount &&
                 it->second.lastUseTick < victim->second.lastUseTick)) {
                victim = it;
            }
        }

        _glyph_cache_bytes -= victim->second.coverage2bpp.size();
        _glyph_cache.erase(victim);
        _cache_stats.glyphCacheEvictions.fetch_add(1, std::memory_order_relaxed);
    }
    noteGlyphCacheState();
}

void TTFfont::evictMetricCacheIfNeeded() const {
    while (_metric_cache.size() >= _metric_cache_entry_limit && !_metric_cache.empty()) {
        auto victim = _metric_cache.begin();
        for (auto it = std::next(_metric_cache.begin()); it != _metric_cache.end(); ++it) {
            if (it->second.useCount < victim->second.useCount ||
                (it->second.useCount == victim->second.useCount &&
                 it->second.lastUseTick < victim->second.lastUseTick)) {
                victim = it;
            }
        }

        _metric_cache.erase(victim);
        _cache_stats.metricCacheEvictions.fetch_add(1, std::memory_order_relaxed);
    }
    noteMetricCacheState();
}

TTFfont::CachedGlyph* TTFfont::findCachedGlyph(uint16_t uniCode, int pixel_size) const {
    _cache_stats.glyphRequests.fetch_add(1, std::memory_order_relaxed);
    const uint64_t key = glyphCacheKey(uniCode, pixel_size);
    auto it = _glyph_cache.find(key);
    if (it == _glyph_cache.end()) {
        return nullptr;
    }

    _cache_stats.glyphCacheHits.fetch_add(1, std::memory_order_relaxed);
    ++it->second.useCount;
    it->second.lastUseTick = ++_cache_tick;
    noteGlyphCacheState();
    return &it->second;
}

const TTFfont::CachedGlyph* TTFfont::loadCachedGlyph(uint16_t uniCode, int pixel_size) const {
    if (CachedGlyph* cached = findCachedGlyph(uniCode, pixel_size)) {
        return cached;
    }

    if (!setPixelSize(pixel_size)) {
        return nullptr;
    }

    FT_Face face = static_cast<FT_Face>(_face);
    if (FT_Get_Char_Index(face, uniCode) == 0) {
        _cache_stats.missingGlyphs.fetch_add(1, std::memory_order_relaxed);
        return nullptr;
    }
    if (FT_Load_Char(face, uniCode, FT_LOAD_RENDER | FT_LOAD_TARGET_NORMAL) != 0) {
        return nullptr;
    }
    _cache_stats.glyphRenderLoads.fetch_add(1, std::memory_order_relaxed);

    const FT_GlyphSlot slot = face->glyph;
    const FT_Bitmap& bitmap = slot->bitmap;
    CachedGlyph glyph;
    glyph.width = static_cast<int>(bitmap.width);
    glyph.rows = static_cast<int>(bitmap.rows);
    glyph.bitmapLeft = slot->bitmap_left;
    glyph.bitmapTop = slot->bitmap_top;
    glyph.useCount = 1;
    glyph.lastUseTick = ++_cache_tick;

    if (bitmap.buffer != nullptr && bitmap.width > 0 && bitmap.rows > 0 &&
        bitmap.pixel_mode == FT_PIXEL_MODE_GRAY) {
        const std::size_t pixel_count =
            static_cast<std::size_t>(bitmap.width) * static_cast<std::size_t>(bitmap.rows);
        glyph.coverage2bpp.assign((pixel_count + 3U) / 4U, 0);
        const int pitch = bitmap.pitch;
        for (int row = 0; row < static_cast<int>(bitmap.rows); ++row) {
            const uint8_t* row_data = nullptr;
            if (pitch >= 0) {
                row_data = bitmap.buffer + row * pitch;
            } else {
                row_data = bitmap.buffer + (static_cast<int>(bitmap.rows) - 1 - row) * (-pitch);
            }
            for (int col = 0; col < static_cast<int>(bitmap.width); ++col) {
                const std::size_t pixel_index =
                    static_cast<std::size_t>(row) * bitmap.width + static_cast<std::size_t>(col);
                const uint8_t level = quantizeCoverage(row_data[col]);
                const unsigned shift = static_cast<unsigned>((pixel_index & 3U) * 2U);
                glyph.coverage2bpp[pixel_index >> 2U] |= static_cast<uint8_t>(level << shift);
            }
        }
    }

    const std::size_t glyph_bytes = glyph.coverage2bpp.size();
    evictGlyphCacheFor(glyph_bytes);
    const uint64_t key = glyphCacheKey(uniCode, pixel_size);
    auto inserted = _glyph_cache.emplace(key, std::move(glyph));
    _glyph_cache_bytes += inserted.first->second.coverage2bpp.size();
    noteGlyphCacheState();
    return &inserted.first->second;
}

bool TTFfont::findCachedMetric(FontMetrics* metrics, uint16_t uniCode) const {
    _cache_stats.metricRequests.fetch_add(1, std::memory_order_relaxed);
    auto it = _metric_cache.find(uniCode);
    if (it == _metric_cache.end()) {
        return false;
    }

    _cache_stats.metricCacheHits.fetch_add(1, std::memory_order_relaxed);
    ++it->second.useCount;
    it->second.lastUseTick = ++_cache_tick;
    *metrics = it->second.metrics;
    noteMetricCacheState();
    return true;
}

bool TTFfont::storeCachedMetric(const FontMetrics& metrics, uint16_t uniCode) const {
    _cache_stats.metricLoads.fetch_add(1, std::memory_order_relaxed);
    evictMetricCacheIfNeeded();
    CachedMetric cached;
    cached.metrics = metrics;
    cached.useCount = 1;
    cached.lastUseTick = ++_cache_tick;
    _metric_cache[uniCode] = cached;
    noteMetricCacheState();
    return true;
}

void TTFfont::getDefaultMetric(FontMetrics* metrics) const {
    if (metrics == nullptr) {
        return;
    }

    metrics->width = kBasePixelSize / 2;
    metrics->x_advance = kBasePixelSize / 2;
    metrics->x_offset = 0;
    metrics->height = kBasePixelSize;
    metrics->y_advance = kBasePixelSize;
    metrics->y_offset = 0;
    metrics->baseline = kBasePixelSize * 3 / 4;

    if (_face == nullptr || !setPixelSize(kBasePixelSize)) {
        return;
    }

    FT_Face face = static_cast<FT_Face>(_face);
    metrics->height = static_cast<int16_t>(std::max(1, round26Dot6(face->size->metrics.height)));
    metrics->y_advance = metrics->height;
    metrics->baseline =
        static_cast<int16_t>(std::max(1, round26Dot6(face->size->metrics.ascender)));
}

bool TTFfont::updateFontMetric(FontMetrics* metrics, uint16_t uniCode) const {
    if (metrics == nullptr) {
        return false;
    }

    getDefaultMetric(metrics);
    if (_face == nullptr || !setPixelSize(kBasePixelSize)) {
        return false;
    }
    if (findCachedMetric(metrics, uniCode)) {
        return true;
    }

    FT_Face face = static_cast<FT_Face>(_face);
    if (FT_Load_Char(face, uniCode, FT_LOAD_DEFAULT) != 0) {
        return false;
    }

    FT_GlyphSlot slot = face->glyph;
    metrics->width = static_cast<int16_t>(std::max(0, ceil26Dot6(slot->metrics.width)));
    metrics->x_advance = static_cast<int16_t>(std::max(1, round26Dot6(slot->advance.x)));
    metrics->x_offset = static_cast<int16_t>(round26Dot6(slot->metrics.horiBearingX));
    return storeCachedMetric(*metrics, uniCode);
}

size_t TTFfont::drawChar(LGFXBase* gfx, int32_t x, int32_t y, uint16_t c, const TextStyle* style,
                         FontMetrics* metrics, int32_t& filled_x) const {
    if (gfx == nullptr || style == nullptr || metrics == nullptr || _face == nullptr) {
        return 0;
    }

    FontMetrics base_metrics;
    getDefaultMetric(&base_metrics);

    const int pixel_size =
        std::max(1, static_cast<int>(std::lround(kBasePixelSize * style->size_y)));
    const CachedGlyph* glyph = loadCachedGlyph(c, pixel_size);
    if (glyph == nullptr) {
        return drawCharDummy(gfx, x, y, scaledBaseMetric(metrics->x_advance, style->size_x),
                             scaledBaseMetric(base_metrics.height, style->size_y), style, filled_x);
    }
    const int x_advance = std::max(1, scaledBaseMetric(metrics->x_advance, style->size_x));
    const float x_rescale = style->size_y == 0.0F ? 1.0F : style->size_x / style->size_y;
    const int x_offset =
        static_cast<int>(std::lround(static_cast<float>(glyph->bitmapLeft) * x_rescale));
    const int baseline = scaledBaseMetric(base_metrics.baseline, style->size_y);
    const int draw_x = x + x_offset;
    const int draw_y = y + baseline - glyph->bitmapTop;

    const bool fill_background = style->back_rgb888 != style->fore_rgb888;
    const bool indexed_palette = gfx->hasPalette() && gfx->getPalette() != nullptr;
    const auto* palette = indexed_palette ? gfx->getPalette() : nullptr;
    const uint8_t foreground_index = static_cast<uint8_t>(style->fore_rgb888 & 0xFFU);
    const uint32_t foreground_rgb =
        indexed_palette ? rgb888(palette[foreground_index]) : style->fore_rgb888;

    auto nearest_palette_index = [&](uint32_t target_rgb) {
        uint8_t best = foreground_index;
        uint32_t best_distance = rgbDistanceSquared(target_rgb, rgb888(palette[best]));
        for (std::size_t candidate_offset = 0; candidate_offset < _indexed_palette_candidate_count;
             ++candidate_offset) {
            const uint8_t candidate = _indexed_palette_candidates[candidate_offset];
            const uint32_t distance = rgbDistanceSquared(target_rgb, rgb888(palette[candidate]));
            if (distance < best_distance) {
                best = candidate;
                best_distance = distance;
            }
        }
        return best;
    };
    const int line_height = std::max(1, scaledBaseMetric(base_metrics.height, style->size_y));
    gfx->startWrite();
    if (fill_background) {
        gfx->writeFillRect(x, y, x_advance, line_height, style->back_rgb888);
    }

    if (!glyph->coverage2bpp.empty() && glyph->width > 0 && glyph->rows > 0) {
        const uint32_t background = fill_background ? style->back_rgb888 : 0xFFFFFF;
        const bool embolden = false;
        for (int row = 0; row < glyph->rows; ++row) {
            for (int col = 0; col < glyph->width; ++col) {
                const std::size_t pixel_index =
                    static_cast<std::size_t>(row) * static_cast<std::size_t>(glyph->width) +
                    static_cast<std::size_t>(col);
                uint8_t alpha = unpackCoverage(glyph->coverage2bpp, pixel_index);
                if (embolden) {
                    if (col > 0) {
                        alpha =
                            std::max(alpha, unpackCoverage(glyph->coverage2bpp, pixel_index - 1U));
                    }
                    if (col + 1 < glyph->width) {
                        alpha =
                            std::max(alpha, unpackCoverage(glyph->coverage2bpp, pixel_index + 1U));
                    }
                }
                if (alpha == 0) {
                    continue;
                }

                const int sx0 = static_cast<int>(std::lround(static_cast<float>(col) * x_rescale));
                const int sx1 = std::max(sx0 + 1, static_cast<int>(std::lround(
                                                      static_cast<float>(col + 1) * x_rescale)));
                if (indexed_palette) {
                    if (alpha == 255) {
                        gfx->writeFillRect(draw_x + sx0, draw_y + row, sx1 - sx0, 1,
                                           foreground_index);
                        continue;
                    }
                    if (_indexed_palette_candidate_count == 0) {
                        // Unknown indexed palettes cannot safely consume an RGB blend as
                        // a raw byte. Preserve a deterministic binary fallback instead.
                        if (alpha >= 128) {
                            gfx->writeFillRect(draw_x + sx0, draw_y + row, sx1 - sx0, 1,
                                               foreground_index);
                        }
                        continue;
                    }
                    for (int destination_x = sx0; destination_x < sx1; ++destination_x) {
                        const int pixel_x = draw_x + destination_x;
                        const int pixel_y = draw_y + row;
                        const uint32_t destination_rgb =
                            rgb888(gfx->readPixelRGB(pixel_x, pixel_y));
                        const uint32_t blended_rgb =
                            blendRgb888(foreground_rgb, destination_rgb, alpha);
                        gfx->writeFillRect(pixel_x, pixel_y, 1, 1,
                                           nearest_palette_index(blended_rgb));
                    }
                    continue;
                }

                const uint32_t color = alpha == 255
                                           ? style->fore_rgb888
                                           : blendRgb888(style->fore_rgb888, background, alpha);
                gfx->writeFillRect(draw_x + sx0, draw_y + row, sx1 - sx0, 1, color);
            }
        }
    }
    gfx->endWrite();

    filled_x = std::max(filled_x, x + x_advance);
    return static_cast<size_t>(x_advance);
}

} // namespace v1
} // namespace lgfx
