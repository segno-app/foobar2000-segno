#include "draw/scroller.h"

#include "look/measures.h"

namespace segno {

using namespace measure;

void scroller::place(const rect& area, float content) {
    m_area = area;
    m_content = content;
    if (m_y.to > most()) m_y.jump(most());
}

void scroller::go(float y) {
    m_y.to = std::clamp(y, 0.f, most());
    if (most() > 0) show_bar();
}

void scroller::jump(float y) { m_y.jump(std::clamp(y, 0.f, most())); }

void scroller::show(float top, float bottom) {
    if (most() <= 0) return;
    if (top < m_y.to) go(top);
    else if (bottom > m_y.to + height(m_area)) go(bottom - height(m_area));
}

void scroller::show_bar() {
    m_seen = scroll_bar_rest;
    m_bar.to = 1;
}

bool scroller::on_bar(point p) const {
    return most() > 0 && p.x >= m_area.right && p.x < m_area.right + scroll_bar_reach && p.y >= m_area.top && p.y < m_area.bottom;
}

void scroller::grab(point p) {
    m_grab_y = p.y;
    m_grab_at = m_y.x;
    show_bar();
}

void scroller::drag(point p) {
    go(m_grab_at + (p.y - m_grab_y) * m_content / std::max(1.f, height(m_area)));
    m_y.jump(m_y.to);
}

float scroller::step(passed t) {
    bool moving = m_y.step(t);
    if (m_seen > 0 && (m_seen -= t.seconds) <= 0) {
        // This step was the bar's rest and may be all of it: its way out begins with the next one.
        m_seen = m_bar.to = 0;
        return 0;
    }
    moving |= m_bar.step(t);
    return moving ? 0 : m_seen > 0 ? m_seen : never;
}

void scroller::begin(painter& p) const {
    // The bar and what stands out to the sides belong to it too, on the left as far as a large cover's shadow: only top and bottom are cut.
    p.cut({m_area.left - margin, m_area.top, m_area.right + scroll_bar_reach, m_area.bottom});
}

rect scroller::bar() const {
    const float h = height(m_area), length = std::max(scroll_bar_least, h * h / m_content);
    return at(m_area.right + (scroll_bar_reach - scroll_bar_width) / 2, m_area.top + (h - length) * (m_y.x / most()), scroll_bar_width, length);
}

void scroller::end(painter& p, const paints& c) const {
    const float deep_top = std::min(scroll_strip, height(m_area) * 0.4f), deep_bottom = std::min(fade_bottom, height(m_area) * 0.4f);
    const float right = m_area.right + scroll_bar_reach, left = m_area.left - scroll_bar_reach;
    if (const float above = std::min(1.f, m_y.x / scroll_strip_grows); fades && fade_top && above > 0) p.ground_strip(left, right, m_area.top, m_area.top + deep_top, above);
    if (const float below = std::min(1.f, (most() - m_y.x) / scroll_strip_grows); fades && deep_bottom > 0 && below > 0)
        p.ground_strip(left, right, m_area.bottom, m_area.bottom - deep_bottom, below);
    if (m_bar.x > 0 && most() > 0) {
        const painter::moved faint(p, m_bar.x, 0, 0);
        p.box(bar(), scroll_bar_width / 2, c.scroll_bar);
    }
    p.uncut();
}

} // namespace segno
