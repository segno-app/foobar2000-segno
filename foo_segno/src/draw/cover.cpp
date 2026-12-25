#include "draw/cover.h"

#include "look/measures.h"

#include <cmath>

namespace segno {

constexpr wchar_t note = 0xE8D6, person = 0xE77B;

void draw_cover(painter& p, const paints& c, const rect& r, ID2D1Bitmap1* bits, bool generated, missing without, float corner_of) {
    const float corner = corner_of > 0 ? corner_of : measure::cover_corner(width(r));
    if (bits && generated) return p.picture(bits, r, 0);
    if (bits) {
        p.picture(bits, r, corner);
    } else {
        p.box(r, corner, c.cover_tile);
        if (without != missing::unknown) p.icon(without == missing::artist ? person : note, centre(r), std::max(measure::sign, width(r) * 0.25f), c.cover_sign);
    }
    p.edge(r, corner, p.hairline(), c.cover_edge);
}

void draw_no_artist(painter& p, const paints& c, const rect& r) {
    p.disc(centre(r), width(r) / 2, c.cover_tile);
    p.icon(person, centre(r), std::max(measure::sign, width(r) * 0.25f), c.cover_sign);
}

void draw_ring(painter& p, point middle, float across, float line, float part, const colour& heard, const colour& rest) {
    p.ring(middle, (across - line) / 2, high_contrast() ? 1 : line, 1, rest); // there the two parts differ by more than their colour
    p.ring(middle, (across - line) / 2, line, part, heard);
}

ComPtr<ID2D1Bitmap1> upload_cover(painter& p, std::span<const uint32_t> pixels) {
    const auto side = static_cast<UINT32>(std::lround(std::sqrt(static_cast<double>(pixels.size()))));
    ComPtr<ID2D1Bitmap1> bits;
    if (side && size_t{side} * side == pixels.size())
        p.dc()->CreateBitmap({side, side}, pixels.data(), side * 4,
            D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE, {DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED}), &bits);
    return bits;
}

} // namespace segno
