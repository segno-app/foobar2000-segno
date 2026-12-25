#pragma once

#include "look/colours.h"

#include <span>

namespace segno {

// A page's colours out of the pixels of its cover (BGRA), as long as Segno serves none: this is the whole interface, so that they can
// come from elsewhere later.
//
// The ground is the colour that covers most of the cover, the ink black or white, whichever stands out more, and the accent the most
// telling other colour of the cover.
cover_palette cover_colours(std::span<const uint32_t> pixels);
constexpr int cover_colours_side = 192; // of the picture it gets: another size has other colours
// How far two colours are apart, from 1 to 21 (WCAG 2).
float contrast(const D2D1_COLOR_F& a, const D2D1_COLOR_F& b);

} // namespace segno