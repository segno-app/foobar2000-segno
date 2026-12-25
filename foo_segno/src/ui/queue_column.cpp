#include "ui/queue_column.h"

#include "look/measures.h"

#include <cmath>
#include <utility>

namespace segno {

using namespace measure;

void queue_column::draw(painter& p, const paints& c) {
    const rect& r = area();
    // Only the upper left corner is round: the others lie outside what is cut out.
    p.dc()->PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_ALIASED);
    p.box({r.left, r.top, r.right + queue_corner, r.bottom + queue_corner}, queue_corner, m_over ? c.pane_over : c.pane);
    p.text(type::queue_title, L"Queue", {r.left + queue_side, r.top + queue_top, r.right - queue_side, r.top + queue_top + queue_title_line}, c.ink);
    p.dc()->PopAxisAlignedClip();
}

float queue_edge::step(passed t) {
    if (!m_pointed || m_rested >= queue_edge_rest) return never;
    m_rested += t.seconds;
    return std::max(0.f, queue_edge_rest - m_rested);
}

void queue_edge::draw(painter& p, const paints& c) {
    const rect& r = area();
    const float x = centre(r).x;
    if (stop() == 0) p.box({x - focus_line / 2, r.top, x + focus_line / 2, r.bottom}, 0, c.ink);
    else if (m_from || (m_pointed && m_rested >= queue_edge_rest)) p.box({x - 0.5f, r.top, x + 0.5f, r.bottom}, 0, c.grip);
}

void queue_edge::hover(std::optional<point> at) {
    const bool pointed = at && inside(area(), *at);
    if (pointed && !m_pointed) m_rested = 0;
    m_pointed = pointed;
}

bool queue_edge::press(point at, bool twice) {
    if (twice) {
        m_do.reset();
        return false;
    }
    m_from = at.x;
    return true;
}

void queue_edge::drag(point at) {
    if (!m_from || (!m_dragged && std::abs(at.x - *m_from) < queue_edge_slack)) return;
    if (!std::exchange(m_dragged, true)) m_do.begin();
    m_do.move(*m_from - at.x);
}

void queue_edge::release(point at) {
    drag(at);
    cancel();
}

void queue_edge::cancel() {
    m_from = {};
    if (std::exchange(m_dragged, false)) m_do.finish();
}

bool queue_edge::key(const key_press& k) {
    if (!k.plain() || (k.code != VK_LEFT && k.code != VK_RIGHT)) return false;
    m_do.begin();
    m_do.move(k.code == VK_LEFT ? queue_edge_step : -queue_edge_step);
    m_do.finish();
    return true;
}

} // namespace segno
