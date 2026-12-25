#include "draw/cover_sheet.h"

#include "draw/cover.h"
#include "look/measures.h"

#include <cmath>

namespace segno {

using namespace measure;

constexpr float rim = 8;
static float reach_of(float side) { return side * (1.5f * playing_shade_soft + playing_shade_down); } // of the shadow, over the cover on each side

void cover_sheet::draw_shade(painter& p, const rect& r, float turn) const { draw(p, m_shade.Get(), reach_of(m_side), r, turn); }
void cover_sheet::draw(painter& p, const rect& r, float turn) const { draw(p, m_cover.Get(), rim, r, turn); }

static ComPtr<ID2D1Bitmap1> painted(painter& p, float side, float dpi, auto&& draw) {
    auto* const dc = p.dc();
    const auto pixels = static_cast<UINT32>(std::ceil(side * dpi / 96));
    ComPtr<ID2D1Bitmap1> made;
    dc->CreateBitmap({pixels, pixels}, nullptr, 0,
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, {DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED}, dpi, dpi), &made);
    if (!made) return made;
    ComPtr<ID2D1Image> target;
    D2D1_MATRIX_3X2_F place{};
    float dpi_x = 0, dpi_y = 0;
    dc->GetDpi(&dpi_x, &dpi_y);
    dc->GetTarget(&target);
    dc->GetTransform(&place);
    dc->SetTarget(made.Get());
    dc->SetDpi(dpi, dpi);
    dc->SetTransform(D2D1::Matrix3x2F::Identity());
    dc->Clear();
    draw();
    dc->SetTarget(target.Get());
    dc->SetDpi(dpi_x, dpi_y);
    dc->SetTransform(place);
    return made;
}

void cover_sheet::make(painter& p, const paints& c, float side, ID2D1Bitmap1* bits, bool generated) {
    const bool same_place = m_cover && m_shade && m_device == p.device() && m_side == side && m_scale == p.scale();
    if (!same_place || m_dark != c.shade) {
        const float down = playing_shade_down * side, soft = playing_shade_soft * side, reach = reach_of(side);
        // It is wide and soft: one pixel for each logical one is enough.
        m_shade = painted(p, side + 2 * reach, 96, [&] { p.shadow(at(reach, reach, side, side), 0, down, soft, c.shade); });
    }
    if (!same_place || m_of.Get() != bits || m_edge != c.cover_edge)
        m_cover = painted(p, side + 2 * rim, 96 * p.scale(), [&] { draw_cover(p, c, at(rim, rim, side, side), bits, generated); });
    m_of = bits, m_side = side, m_scale = p.scale(), m_edge = c.cover_edge, m_dark = c.shade, m_device = p.device();
}

void cover_sheet::draw(painter& p, ID2D1Bitmap1* picture, float around, const rect& r, float turn) const {
    if (!picture) return;
    const float k = width(r) / m_side, all = picture->GetSize().width * k;
    p.turned(picture, at(r.left - around * k, r.top - around * k, all, all), centre(r), turn, playing_away * width(r));
}

} // namespace segno
