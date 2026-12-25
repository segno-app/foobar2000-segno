#include "draw/lean.h"

#include "look/measures.h"

#include <algorithm>

namespace segno {

void lean::go(std::optional<point> mouse, const rect& r) {
    if (mouse && !inside(r, *mouse)) mouse.reset();
    const point m = centre(r);
    m_across.to = mouse ? (mouse->x - m.x) / width(r) * measure::cover_lean : 0;
    m_down.to = mouse ? (mouse->y - m.y) / height(r) * measure::cover_lean : 0;
}

float lean::step(passed t) {
    bool moving = m_across.step(t);
    moving |= m_down.step(t);
    return next_step(moving);
}

} // namespace segno
