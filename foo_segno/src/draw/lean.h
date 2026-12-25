#pragma once

#include "draw/spring.h"
#include "draw/painter.h"

#include <optional>

namespace segno {

// How far a large cover leans away from the mouse (FB-UI-07): the side under it goes back, and without it the cover comes back to where
// it was. It draws nothing.
//
// UI thread only; a member of what the cover belongs to.
class lean {
public:
    void go(std::optional<point> mouse, const rect& cover);
    float step(passed t);
    bool flat() const { return m_across.x == 0 && m_down.x == 0; }
    tilt now() const { return {m_across.x, m_down.x}; }

private:
    spring m_across{0, 11, 0.02f, 0.75f}, m_down{0, 11, 0.02f, 0.75f};
};

} // namespace segno
