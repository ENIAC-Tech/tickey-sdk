// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#pragma once

#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

namespace Ui {

struct Rgb {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

struct LinearRgb {
    float r;
    float g;
    float b;
};

enum class SpectraPaletteKind : uint8_t {
    ColorQual,
    ColorFast,
};

const Rgb& spectraColor(uint8_t index, SpectraPaletteKind kind = SpectraPaletteKind::ColorQual);
const uint8_t* spectraCandidateIndexes(SpectraPaletteKind kind, size_t* count);
const float* spectraLinearLookup();
const LinearRgb* spectraLinearPalette(SpectraPaletteKind kind);
float spectraLinearChannel(uint8_t channel);
void spectraLinearColor(uint8_t index, SpectraPaletteKind kind, float* r, float* g, float* b);
uint8_t nearestSpectraIndex(uint8_t r, uint8_t g, uint8_t b,
                            SpectraPaletteKind kind = SpectraPaletteKind::ColorQual);
uint8_t nearestSpectraIndex(float r, float g, float b,
                            SpectraPaletteKind kind = SpectraPaletteKind::ColorQual);
uint8_t nearestSpectraLinearIndex(float r, float g, float b,
                                  SpectraPaletteKind kind = SpectraPaletteKind::ColorQual);
uint8_t remapSpectraIndex(uint8_t index, SpectraPaletteKind source_kind,
                          SpectraPaletteKind target_kind);
/** Returns a permanent 256-entry source-index to target-index lookup table. */
const uint8_t* spectraRemapLut(SpectraPaletteKind source_kind, SpectraPaletteKind target_kind);
uint8_t spectraWhiteIndex(SpectraPaletteKind kind);
uint8_t nearestMonoIndex(uint8_t r, uint8_t g, uint8_t b);
void spectraDitherYield();

inline float clampSpectraChannel(float value) {
    if (value < 0.0F) {
        return 0.0F;
    }
    if (value > 255.0F) {
        return 255.0F;
    }
    return value;
}

static constexpr float kSpectraDisplayGamma = 1.8F;
static constexpr float kSpectraErrorDiffusionFactor = 0.9F;
// V3 keeps the V1 error-diffusion flow but excludes quality-palette indexes
// 16..21, whose physical panel output has the strongest red color cast.
static constexpr uint8_t kSpectraDitherAlgorithmVersion = 3u;
static constexpr uint8_t kSpectraWhiteIndex = 11u;
static constexpr uint8_t kSpectraFastWhiteIndex = 21u;
static constexpr float kSpectraWhiteLinearThreshold = 0.985F;

inline bool isSpectraWhiteLinear(float r, float g, float b) {
    return r >= kSpectraWhiteLinearThreshold && g >= kSpectraWhiteLinearThreshold &&
           b >= kSpectraWhiteLinearThreshold;
}

template <typename Pixel>
bool ditherSpectraPixels(const Pixel* pixels, uint8_t* out, int width, int height,
                         SpectraPaletteKind kind = SpectraPaletteKind::ColorQual) {
    if (pixels == nullptr || out == nullptr || width <= 0 || height <= 0) {
        return false;
    }

    const size_t row_len = static_cast<size_t>(width);
    const size_t error_len = row_len * 2u * 3u;
    float* errors = static_cast<float*>(calloc(error_len, sizeof(float)));
    if (errors == nullptr) {
        return false;
    }
    float* err_r = errors;
    float* err_g = err_r + row_len * 2u;
    float* err_b = err_g + row_len * 2u;
    const float* linear = spectraLinearLookup();
    size_t candidate_count = 0;
    const uint8_t* candidate_indexes = spectraCandidateIndexes(kind, &candidate_count);
    const LinearRgb* linear_palette = spectraLinearPalette(kind);

    auto diffuse = [&](int x, int y, float er, float eg, float eb, float weight) {
        if (x < 0 || x >= width || y < 0 || y >= height) {
            return;
        }
        const size_t idx = static_cast<size_t>(y & 1) * row_len + static_cast<size_t>(x);
        err_r[idx] += er * weight;
        err_g[idx] += eg * weight;
        err_b[idx] += eb * weight;
    };

    for (int y = 0; y < height; ++y) {
        const size_t cur = static_cast<size_t>(y & 1) * row_len;
        for (int x = 0; x < width; ++x) {
            const size_t i = static_cast<size_t>(y) * row_len + static_cast<size_t>(x);
            const size_t e = cur + static_cast<size_t>(x);
            const float rr = linear[pixels[i].r] + err_r[e];
            const float gg = linear[pixels[i].g] + err_g[e];
            const float bb = linear[pixels[i].b] + err_b[e];

            uint8_t index = spectraWhiteIndex(kind);
            if (!isSpectraWhiteLinear(rr, gg, bb)) {
                float best_dist = FLT_MAX;
                index = candidate_indexes[0];
                for (size_t c = 0; c < candidate_count; ++c) {
                    const uint8_t candidate = candidate_indexes[c];
                    const LinearRgb& q = linear_palette[candidate];
                    const float dr = rr - q.r;
                    const float dg = gg - q.g;
                    const float db = bb - q.b;
                    const float dist = dr * dr + dg * dg + db * db;
                    if (dist < best_dist) {
                        best_dist = dist;
                        index = candidate;
                    }
                }
            }
            out[i] = index;

            const LinearRgb& q = linear_palette[index];
            const float er = rr - q.r;
            const float eg = gg - q.g;
            const float eb = bb - q.b;

            diffuse(x + 1, y, er, eg, eb, kSpectraErrorDiffusionFactor * 7.0F / 16.0F);
            diffuse(x - 1, y + 1, er, eg, eb, kSpectraErrorDiffusionFactor * 3.0F / 16.0F);
            diffuse(x, y + 1, er, eg, eb, kSpectraErrorDiffusionFactor * 5.0F / 16.0F);
            diffuse(x + 1, y + 1, er, eg, eb, kSpectraErrorDiffusionFactor * 1.0F / 16.0F);
        }

        for (size_t x = 0; x < row_len; ++x) {
            err_r[cur + x] = 0.0F;
            err_g[cur + x] = 0.0F;
            err_b[cur + x] = 0.0F;
        }
        if ((y & 0x0F) == 0x0F) {
            spectraDitherYield();
        }
    }

    free(errors);
    return true;
}

} // namespace Ui
