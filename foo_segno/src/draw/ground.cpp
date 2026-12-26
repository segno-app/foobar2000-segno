#include "draw/ground.h"

#include "look/measures.h"

#include <cmath>
#include <random>
#include <vector>

namespace segno {

// More than eight bits for each colour: the steps of eight are what shows as bands in a wide shadow.
constexpr D2D1_PIXEL_FORMAT fine{DXGI_FORMAT_R16G16B16A16_FLOAT, D2D1_ALPHA_MODE_PREMULTIPLIED};
constexpr UINT noise_side = 128;

static bool same(const rect& a, const rect& b) { return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom; }

// Noise of half a step to both sides, so that the step to eight bits falls at random and no edge of a band is left.
void ground::make_noise(ID2D1DeviceContext* dc) {
    std::minstd_rand random;
    std::uniform_real_distribution<float> step(-0.5f / 255, 0.5f / 255);
    std::vector<float> pixels(size_t{4} * noise_side * noise_side);
    for (size_t i = 0; i < pixels.size(); i += 4) pixels[i] = pixels[i + 1] = pixels[i + 2] = step(random);
    dc->CreateBitmap({noise_side, noise_side}, pixels.data(), noise_side * 4 * sizeof(float),
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE, {DXGI_FORMAT_R32G32B32A32_FLOAT, D2D1_ALPHA_MODE_PREMULTIPLIED}), &m_noise);
}

void ground::lay(painter& p, const paints& c, float w, float h, const rect& cover) {
    auto* const dc = p.dc();
    const float dpi = 96 * p.scale();
    const D2D1_SIZE_U pixels{static_cast<UINT>(std::ceil(w * p.scale())), static_cast<UINT>(std::ceil(h * p.scale()))};
    const bool same_device = m_device == p.device() && m_picture;
    const bool same_size = same_device && m_picture->GetPixelSize().width == pixels.width && m_picture->GetPixelSize().height == pixels.height;
    if (!same_device) make_noise(dc);
    if (!same_size) dc->CreateBitmap(pixels, nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, fine, dpi, dpi), m_picture.ReleaseAndGetAddressOf());
    if (!m_picture) return;
    if (!same_size || c.ground != m_ground || c.shade != m_shade || !same(cover, m_cover)) {
        m_ground = c.ground;
        m_shade = c.shade;
        m_cover = cover;
        m_device = p.device();
        ComPtr<ID2D1Image> target;
        dc->GetTarget(&target);
        dc->SetTarget(m_picture.Get());
        paint(p, w, h);
        dc->SetTarget(target.Get());
    }
    p.stand_on(m_picture.Get());
}

void ground::paint(painter& p, float w, float h) const {
    using namespace measure;
    auto* const dc = p.dc();
    ComPtr<ID2D1SolidColorBrush> plain;
    // On a whole step of eight bits, so that the noise changes it only where the shadow does.
    auto flat = m_ground.d2d();
    for (float* const part : {&flat.r, &flat.g, &flat.b}) *part = std::round(*part * 255) / 255;
    dc->CreateSolidColorBrush(flat, &plain);
    dc->FillRectangle({0, 0, w, h}, plain.Get());
    const float side = width(m_cover), down = playing_shade_down * side, soft = playing_shade_soft * side, inset = shade_top * soft;
    if (side <= 0) return;
    p.shadow(m_cover, 0, down, soft, m_shade, inset);
    const rect shadow = grown(m_cover, 1.5f * soft); // Windows ends the blur at three deviations
    paint_noise(dc, {shadow.left, shadow.top + down + inset, shadow.right, shadow.bottom + down});
}

void ground::paint_noise(ID2D1DeviceContext* dc, const rect& where) const {
    ComPtr<ID2D1BitmapBrush1> noise;
    dc->CreateBitmapBrush(m_noise.Get(), D2D1::BitmapBrushProperties1(D2D1_EXTEND_MODE_WRAP, D2D1_EXTEND_MODE_WRAP), &noise);
    dc->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_ADD);
    dc->FillRectangle(where, noise.Get());
    dc->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
}

void draw_over(painter& p, const paints& c, const rect& r, float corner) {
    p.shadow(r, corner, measure::over_shade_down, measure::over_shade_soft, c.over_shade);
    p.box(r, corner, c.over);
    p.edge(r, corner, 1, c.over_edge);
}

} // namespace segno
