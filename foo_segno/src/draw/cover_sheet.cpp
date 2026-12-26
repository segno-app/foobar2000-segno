#include "draw/cover_sheet.h"

#include "draw/cover.h"
#include "look/measures.h"

#include <cmath>

namespace segno {

using namespace measure;

constexpr float rim = 8;
static float reach_of(float side) { return side * (1.5f * playing_shade_soft + playing_shade_down); } // of the shadow, over the cover on each side

void cover_sheet::draw_shade(painter& p, const rect& r, tilt by) const { draw(p, m_shade.Get(), reach_of(m_side), r, by); }
void cover_sheet::draw(painter& p, const rect& r, tilt by) const { draw(p, m_cover.Get(), rim, r, by); }

void cover_sheet::make(painter& p, const paints& c, float side, ID2D1Bitmap1* bits, bool generated) {
    const bool same_place = m_cover && m_shade && m_device == p.device() && m_side == side && m_scale == p.scale();
    if (!same_place || m_dark != c.shade) {
        const float down = playing_shade_down * side, soft = playing_shade_soft * side, reach = reach_of(side);
        // It is wide and soft: one pixel for each logical one is enough.
        m_shade = p.painted(side + 2 * reach, side + 2 * reach, 96, [&] { p.shadow(at(reach, reach, side, side), 0, down, soft, c.shade, shade_top * soft); });
    }
    if (!same_place || m_of.Get() != bits || m_edge != c.cover_edge)
        m_cover = p.painted(side + 2 * rim, side + 2 * rim, 96 * p.scale(), [&] { draw_cover(p, c, at(rim, rim, side, side), bits, generated); });
    m_of = bits, m_side = side, m_scale = p.scale(), m_edge = c.cover_edge, m_dark = c.shade, m_device = p.device();
}

void cover_sheet::draw(painter& p, ID2D1Bitmap1* picture, float around, const rect& r, tilt by) const {
    if (!picture) return;
    const float k = width(r) / m_side, all = picture->GetSize().width * k;
    p.turned(picture, at(r.left - around * k, r.top - around * k, all, all), centre(r), by, cover_away * width(r));
}

} // namespace segno
