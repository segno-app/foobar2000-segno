#pragma once

#include "draw/painter.h"

#include <cstdint>
#include <span>

namespace segno {

// The picture part of a cover (design guide §4): corners by its size, its edge, and the sign for a missing one.
// Marks and ▶ are not its job. bits may be null: then it is a quiet tile.
void draw_cover(painter& p, const paints& c, const rect& r, ID2D1Bitmap1* bits);

// Brings a square picture's pixels (BGRA, premultiplied) to the graphics device. Valid while painter::device() stays the same.
ComPtr<ID2D1Bitmap1> upload_cover(painter& p, std::span<const uint32_t> pixels);

} // namespace segno
