#pragma once

#include "look/colours.h"

#include <span>

namespace segno {

// Now Playing's colours out of the pixels of the playing cover (BGRA), as long as Segno serves none: this is the whole interface, so
// that they can come from elsewhere later.
//
// The ground is the colour that covers most of the cover, the ink black or white, whichever stands out more, and the accent the most
// telling other colour of the cover.
now_playing_colours cover_colours(std::span<const uint32_t> pixels);
constexpr int cover_colours_side = 192; // of the picture it gets: another size has other colours

} // namespace segno