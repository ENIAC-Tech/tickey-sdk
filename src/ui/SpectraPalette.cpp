// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include "ui/SpectraPalette.h"

#include <float.h>
#include <math.h>

#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif

namespace {

constexpr Ui::Rgb rgb(uint32_t xrgb) {
    return Ui::Rgb{
        static_cast<uint8_t>((xrgb >> 16) & 0xFFu),
        static_cast<uint8_t>((xrgb >> 8) & 0xFFu),
        static_cast<uint8_t>(xrgb & 0xFFu),
    };
}

// Preserve the order of the panel indexes. Only the candidate lists below
// are valid targets when mapping arbitrary RGB colors.
// clang-format off
constexpr Ui::Rgb kQualPalette[256] = {
    rgb(0xFFFFFF), rgb(0xFFFFFF), rgb(0xFFFFFF), rgb(0x1F192B),
    rgb(0x2E2137), rgb(0x402E42), rgb(0x543337), rgb(0xA35B3A),
    rgb(0x2E61BC), rgb(0x83AACE), rgb(0xBFD3DD), rgb(0xD7E3E3),
    rgb(0xFFFFFF), rgb(0xFFFFFF), rgb(0xFFFFFF), rgb(0xFFFFFF),
    rgb(0x1B3492), rgb(0x1945AA), rgb(0x1B49B2), rgb(0x1E51B6),
    rgb(0x4276BF), rgb(0x6992C4), rgb(0x98778B), rgb(0xD1A69D),
    rgb(0x184591), rgb(0x225B97), rgb(0x276198), rgb(0x2D6A9B),
    rgb(0x4883A3), rgb(0x6497A6), rgb(0x80A998), rgb(0xAABF8F),
    rgb(0x67191E), rgb(0x82131B), rgb(0x85131B), rgb(0x88151E),
    rgb(0x9D151C), rgb(0xAA1821), rgb(0xAF181E), rgb(0xC42E21),
    rgb(0x37223D), rgb(0x432540), rgb(0x482742), rgb(0x4C2A45),
    rgb(0x73394F), rgb(0x94495A), rgb(0xA65860), rgb(0xC5887C),
    rgb(0x1C4345), rgb(0x36673F), rgb(0x487942), rgb(0x578543),
    rgb(0x6C9137), rgb(0x7C9A2E), rgb(0x9AA922), rgb(0xBCBB13),
    rgb(0x3A464E), rgb(0x979B30), rgb(0xCDB90F), rgb(0xF0D307),
    rgb(0xF3D607), rgb(0xFFFFFF), rgb(0xFFFFFF), rgb(0xFFFFFF),
};

constexpr Ui::Rgb kFastPalette[256] = {
    rgb(0xFFFFFF), rgb(0xFFFFFF), rgb(0xFFFFFF), rgb(0x1E192F),
    rgb(0x3E2538), rgb(0x6C3E48), rgb(0x753C31), rgb(0xAC613A),
    rgb(0x29294F), rgb(0x3A3E5B), rgb(0x454664), rgb(0x4E4E66),
    rgb(0x79727A), rgb(0x96837F), rgb(0xAB9178), rgb(0xC6AA82),
    rgb(0x2D3870), rgb(0x6E728B), rgb(0xA3A4A9), rgb(0xC5C5BB),
    rgb(0xFFFFFF), rgb(0xC9C9BF), rgb(0xFFFFFF), rgb(0xFFFFFF),
    rgb(0x222254), rgb(0x252557), rgb(0x26265C), rgb(0x282760),
    rgb(0x423F6E), rgb(0x6B5675), rgb(0x856C70), rgb(0xB69284),
    rgb(0x153C87), rgb(0x205490), rgb(0x265A93), rgb(0x2A5F95),
    rgb(0x467C9E), rgb(0x6993A3), rgb(0x81A299), rgb(0xADB898),
    rgb(0x3F181D), rgb(0x5A181C), rgb(0x5E171B), rgb(0x61191D),
    rgb(0x801E1F), rgb(0x952523), rgb(0x9D2D2B), rgb(0xB44720),
    rgb(0x263753), rgb(0x416565), rgb(0x517569), rgb(0x5E7F6A),
    rgb(0x7B9570), rgb(0x91A26E), rgb(0xA9AA64), rgb(0xC2BB60),
    rgb(0x3E3749), rgb(0x91844D), rgb(0xBBA746), rgb(0xD3B93E),
    rgb(0xFFFFFF), rgb(0xFFFFFF), rgb(0xFFFFFF), rgb(0xDBC639),
};

constexpr uint8_t kQualCandidateIndexes[] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 22, 23,
    24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39,
    40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55,
    56, 57, 58, 59, 60,
};

constexpr uint8_t kFastCandidateIndexes[] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 21,
    24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39,
    40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55,
    56, 57, 58, 59, 63,
};

// clang-format on

struct RemapLut {
    uint8_t values[256];
};

constexpr uint32_t rgbDistance(const Ui::Rgb& lhs, const Ui::Rgb& rhs) {
    const int32_t dr = static_cast<int32_t>(lhs.r) - rhs.r;
    const int32_t dg = static_cast<int32_t>(lhs.g) - rhs.g;
    const int32_t db = static_cast<int32_t>(lhs.b) - rhs.b;
    return static_cast<uint32_t>(dr * dr + dg * dg + db * db);
}

template <size_t CandidateCount>
constexpr uint8_t nearestRemapIndex(const Ui::Rgb& source, const Ui::Rgb (&target_palette)[256],
                                    const uint8_t (&candidates)[CandidateCount],
                                    uint8_t target_white_index) {
    if (source.r >= 252u && source.g >= 252u && source.b >= 252u) {
        return target_white_index;
    }

    uint8_t best = candidates[0];
    uint32_t best_distance = rgbDistance(source, target_palette[best]);
    for (size_t i = 1; i < CandidateCount; ++i) {
        const uint8_t candidate = candidates[i];
        const uint32_t distance = rgbDistance(source, target_palette[candidate]);
        if (distance < best_distance) {
            best = candidate;
            best_distance = distance;
        }
    }
    return best;
}

template <size_t CandidateCount>
constexpr RemapLut buildRemapLut(const Ui::Rgb (&source_palette)[256], uint8_t source_white_index,
                                 const Ui::Rgb (&target_palette)[256],
                                 const uint8_t (&target_candidates)[CandidateCount],
                                 uint8_t target_white_index) {
    RemapLut lut = {};
    for (size_t i = 0; i < 256; ++i) {
        lut.values[i] = i == source_white_index
                            ? target_white_index
                            : nearestRemapIndex(source_palette[i], target_palette,
                                                target_candidates, target_white_index);
    }
    return lut;
}

constexpr RemapLut buildIdentityLut() {
    RemapLut lut = {};
    for (size_t i = 0; i < 256; ++i) {
        lut.values[i] = static_cast<uint8_t>(i);
    }
    return lut;
}

constexpr RemapLut kIdentityLut = buildIdentityLut();
constexpr RemapLut kQualToFastLut =
    buildRemapLut(kQualPalette, 11u, kFastPalette, kFastCandidateIndexes, 21u);
constexpr RemapLut kFastToQualLut =
    buildRemapLut(kFastPalette, 21u, kQualPalette, kQualCandidateIndexes, 11u);

const Ui::Rgb* paletteFor(Ui::SpectraPaletteKind kind) {
    return kind == Ui::SpectraPaletteKind::ColorFast ? kFastPalette : kQualPalette;
}

const uint8_t* candidateIndexesFor(Ui::SpectraPaletteKind kind, size_t* count) {
    if (kind == Ui::SpectraPaletteKind::ColorFast) {
        *count = sizeof(kFastCandidateIndexes) / sizeof(kFastCandidateIndexes[0]);
        return kFastCandidateIndexes;
    }
    *count = sizeof(kQualCandidateIndexes) / sizeof(kQualCandidateIndexes[0]);
    return kQualCandidateIndexes;
}

float sq(float value) {
    return value * value;
}

float s_linear_lookup[256] = {};
Ui::LinearRgb s_qual_linear_palette[256] = {};
Ui::LinearRgb s_fast_linear_palette[256] = {};
bool s_linear_tables_ready = false;

void initLinearTables() {
    if (s_linear_tables_ready) {
        return;
    }

    for (int i = 0; i < 256; ++i) {
        s_linear_lookup[i] = powf(static_cast<float>(i) / 255.0F, Ui::kSpectraDisplayGamma);
    }
    for (int i = 0; i < 256; ++i) {
        const Ui::Rgb& qual = kQualPalette[i];
        s_qual_linear_palette[i] = Ui::LinearRgb{
            s_linear_lookup[qual.r],
            s_linear_lookup[qual.g],
            s_linear_lookup[qual.b],
        };
        const Ui::Rgb& fast = kFastPalette[i];
        s_fast_linear_palette[i] = Ui::LinearRgb{
            s_linear_lookup[fast.r],
            s_linear_lookup[fast.g],
            s_linear_lookup[fast.b],
        };
    }
    s_linear_tables_ready = true;
}

} // namespace

namespace Ui {

const Rgb& spectraColor(uint8_t index, SpectraPaletteKind kind) {
    return paletteFor(kind)[index];
}

const uint8_t* spectraCandidateIndexes(SpectraPaletteKind kind, size_t* count) {
    if (count == nullptr) {
        return nullptr;
    }
    return candidateIndexesFor(kind, count);
}

const float* spectraLinearLookup() {
    initLinearTables();
    return s_linear_lookup;
}

const LinearRgb* spectraLinearPalette(SpectraPaletteKind kind) {
    initLinearTables();
    return kind == SpectraPaletteKind::ColorFast ? s_fast_linear_palette : s_qual_linear_palette;
}

float spectraLinearChannel(uint8_t channel) {
    return spectraLinearLookup()[channel];
}

void spectraLinearColor(uint8_t index, SpectraPaletteKind kind, float* r, float* g, float* b) {
    const LinearRgb& color = spectraLinearPalette(kind)[index];
    if (r != nullptr) {
        *r = color.r;
    }
    if (g != nullptr) {
        *g = color.g;
    }
    if (b != nullptr) {
        *b = color.b;
    }
}

uint8_t nearestSpectraIndex(uint8_t r, uint8_t g, uint8_t b, SpectraPaletteKind kind) {
    return nearestSpectraIndex(static_cast<float>(r), static_cast<float>(g), static_cast<float>(b),
                               kind);
}

uint8_t nearestSpectraIndex(float r, float g, float b, SpectraPaletteKind kind) {
    r = clampSpectraChannel(r);
    g = clampSpectraChannel(g);
    b = clampSpectraChannel(b);

    size_t candidate_count = 0;
    const uint8_t* candidate_indexes = candidateIndexesFor(kind, &candidate_count);
    const Rgb* palette = paletteFor(kind);

    if (r >= 252.0F && g >= 252.0F && b >= 252.0F) {
        return spectraWhiteIndex(kind);
    }

    float best_dist = FLT_MAX;
    uint8_t best = 0;
    for (size_t i = 0; i < candidate_count; ++i) {
        const uint8_t index = candidate_indexes[i];
        const Rgb& c = palette[index];
        const float dist = sq(r - static_cast<float>(c.r)) + sq(g - static_cast<float>(c.g)) +
                           sq(b - static_cast<float>(c.b));
        if (dist < best_dist) {
            best_dist = dist;
            best = index;
        }
    }
    return best;
}

uint8_t nearestSpectraLinearIndex(float r, float g, float b, SpectraPaletteKind kind) {
    if (isSpectraWhiteLinear(r, g, b)) {
        return spectraWhiteIndex(kind);
    }

    size_t candidate_count = 0;
    const uint8_t* candidate_indexes = candidateIndexesFor(kind, &candidate_count);
    const LinearRgb* palette = spectraLinearPalette(kind);

    float best_dist = FLT_MAX;
    uint8_t best = candidate_indexes[0];
    for (size_t i = 0; i < candidate_count; ++i) {
        const uint8_t index = candidate_indexes[i];
        const LinearRgb& c = palette[index];
        const float dist = sq(r - c.r) + sq(g - c.g) + sq(b - c.b);
        if (dist < best_dist) {
            best_dist = dist;
            best = index;
        }
    }
    return best;
}

uint8_t remapSpectraIndex(uint8_t index, SpectraPaletteKind source_kind,
                          SpectraPaletteKind target_kind) {
    return spectraRemapLut(source_kind, target_kind)[index];
}

const uint8_t* spectraRemapLut(SpectraPaletteKind source_kind, SpectraPaletteKind target_kind) {
    if (source_kind == target_kind) {
        return kIdentityLut.values;
    }
    return source_kind == SpectraPaletteKind::ColorQual ? kQualToFastLut.values
                                                        : kFastToQualLut.values;
}

uint8_t spectraWhiteIndex(SpectraPaletteKind kind) {
    return kind == SpectraPaletteKind::ColorFast ? kSpectraFastWhiteIndex : kSpectraWhiteIndex;
}

uint8_t nearestMonoIndex(uint8_t r, uint8_t g, uint8_t b) {
    const uint16_t luma = static_cast<uint16_t>(r) * 77u + static_cast<uint16_t>(g) * 150u +
                          static_cast<uint16_t>(b) * 29u;
    return luma >= 32768u ? 0 : 3;
}

void spectraDitherYield() {
#ifdef ESP_PLATFORM
    vTaskDelay(1);
#endif
}

} // namespace Ui
