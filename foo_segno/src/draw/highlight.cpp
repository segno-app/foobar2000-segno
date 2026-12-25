#include "draw/highlight.h"

#include "look/measures.h"

namespace segno {

rect row_plate(const rect& r) { return {r.left, r.top + measure::row_plate_in, r.right, r.bottom - measure::row_plate_in}; }

void highlight::go(const std::optional<rect>& row, const rect& list) {
    const bool away = m_seen.to == 0 && m_seen.x < 0.05f;
    m_seen.to = row ? 1.f : 0.f;
    if (!row) return;
    m_left.to = row->left - list.left, m_top.to = row->top - list.top;
    m_right.to = row->right - list.left, m_bottom.to = row->bottom - list.top;
    if (!away) return;
    for (spring* const s : {&m_left, &m_top, &m_right, &m_bottom}) s->jump(s->to); // it appears in place
}

float highlight::step(passed t) {
    bool moving = false;
    for (spring* const s : {&m_left, &m_top, &m_right, &m_bottom, &m_seen}) moving |= s->step(t);
    return next_step(moving);
}

void highlight::draw(painter& p, const colour& c, float corner, const rect& list) const {
    if (m_seen.x <= 0) return;
    const painter::moved way(p, m_seen.x, 0, 0);
    p.box(row_plate({list.left + m_left.x, list.top + m_top.x, list.left + m_right.x, list.top + m_bottom.x}), corner, c);
}

} // namespace segno
