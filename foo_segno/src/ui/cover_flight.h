#pragma once

#include "draw/spring.h"
#include "look/colours.h"
#include "ui/pictures.h"

#include <optional>

namespace segno {

// The cover that two pages have: from its place on the one it flies to its large place on the other, and on the way back home (FB-UI-07).
// While it flies, neither page shows it.
//
// UI thread only; a member of the frame.
class cover_flight {
public:
    explicit cover_flight(pictures& covers) : m_covers(covers) {}

    void out(const shown_cover& from, const shown_cover& large, colour from_shade, colour large_shade);
    void home(const shown_cover& to, const shown_cover& large, colour to_shade, colour large_shade);
    void end(bool landed = false);
    // Where the page in front has it now: that may scroll or get its songs meanwhile. large: its large cover.
    void follow(const std::optional<shown_cover>& large);
    bool step(passed t); // true while it flies
    bool flies() const { return m_flies; }
    rect place() const;
    void draw_shade(painter& p) const;
    void draw(painter& p, const paints& c) const;

private:
    void begin(const shown_cover& home, const shown_cover& large, colour home_shade, colour large_shade, float from);
    pictures& m_covers;
    bool m_flies = false;
    shown_cover m_small, m_large;
    colour m_small_shade, m_large_shade;
    spring m_way{0, 18, 0.0004f}; // 0 at the small place, 1 at the large one; fine enough to land within a fraction of a pixel
};

} // namespace segno
