#include "look/cover_colours.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace segno {
namespace {

using real = D2D1_COLOR_F;

float channel(float c) { return c <= 0.03928f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }
float luminance(const real& c) { return 0.2126f * channel(c.r) + 0.7152f * channel(c.g) + 0.0722f * channel(c.b); }
float chroma(const real& c) { return std::max({c.r, c.g, c.b}) - std::min({c.r, c.g, c.b}); }
real mix(const real& a, const real& b, float t) { return {lerp(a.r, b.r, t), lerp(a.g, b.g, t), lerp(a.b, b.b, t), 1}; }

struct bin {
    float r = 0, g = 0, b = 0;
    int n = 0;
    real mean() const {
        const auto count = static_cast<float>(n);
        return {r / count, g / count, b / count, 1};
    }
};

} // namespace

float contrast(const real& a, const real& b) {
    const float x = luminance(a), y = luminance(b);
    return (std::max(x, y) + 0.05f) / (std::min(x, y) + 0.05f);
}

cover_palette cover_colours(std::span<const uint32_t> pixels) {
    if (pixels.empty()) return standard_playing;
    std::vector<bin> bins(4096);
    for (const uint32_t p : pixels) {
        const uint32_t r = p >> 16 & 255, g = p >> 8 & 255, b = p & 255;
        auto& x = bins[(r >> 4) << 8 | (g >> 4) << 4 | b >> 4];
        x.r += static_cast<float>(r) / 255, x.g += static_cast<float>(g) / 255, x.b += static_cast<float>(b) / 255;
        ++x.n;
    }
    const real main = std::ranges::max_element(bins, {}, &bin::n)->mean(), white{1, 1, 1, 1}, black{0, 0, 0, 1};
    const bool dark = contrast(main, white) > contrast(main, black);
    // The ground keeps a little distance from the cover, which has the same main colour.
    const real ground = dark ? mix(main, white, luminance(main) < 0.02f ? 0.035f : 0.02f) : mix(main, black, 0.045f);
    const real ink = dark ? mix(white, main, 0.05f) : mix(black, main, 0.1f);

    float best = 0;
    real accent = ink;
    for (const bin& x : bins) {
        if (x.n == 0 || x.n < static_cast<int>(pixels.size() / 70)) continue;
        const real c = x.mean();
        const float k = contrast(c, ground);
        if (k < 1.7f) continue;
        const float score = std::pow(static_cast<float>(x.n), 0.35f) * std::min(k, 4.f) * (0.15f + chroma(c));
        if (score > best) best = score, accent = c;
    }
    // Too close to the ground: some steps towards the ink.
    for (int i = 0; i < 12 && contrast(accent, ground) < 3; ++i) accent = mix(accent, ink, 0.12f);
    const auto rounded = [](const real& c) {
        const auto byte = [](float v) { return static_cast<uint8_t>(std::lround(std::clamp(v, 0.f, 1.f) * 255)); };
        return colour::from_rgb(byte(c.r), byte(c.g), byte(c.b));
    };
    return {rounded(ground), rounded(ink), rounded(accent)};
}

} // namespace segno