#pragma once

#include "draw/painter.h"

#include <cstdint>
#include <span>

namespace segno {

enum class missing { music, artist, unknown }; // whose picture is not there, and so which sign stands in its place; unknown: none yet
// The picture part of a cover (design guide §4): corners by its size, its edge, and the sign for a missing one.
// Marks and ▶ are not its job. bits may be null: then it is a quiet tile. generated: a transparent picture that Segno made itself. It has
// no edge, no ground and no cut corners.
void draw_cover(painter& p, const paints& c, const rect& r, ID2D1Bitmap1* bits, bool generated, missing without = missing::music, float corner_of = 0);
// The place of an artist without a picture, in a circle as everywhere but on the artist's own page.
void draw_no_artist(painter& p, const paints& c, const rect& r);
// A ring this wide: how much of an album was heard, from the top and clockwise.
void draw_ring(painter& p, point middle, float across, float line, float part, const colour& heard, const colour& rest);

// Brings a square picture's pixels (BGRA, premultiplied) to the graphics device. Valid while painter::device() stays the same.
ComPtr<ID2D1Bitmap1> upload_cover(painter& p, std::span<const uint32_t> pixels);

} // namespace segno
