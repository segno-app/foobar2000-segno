#include "ui/composite.h"

#include "look/measures.h"

#include <algorithm>
#include <ranges>
#include <utility>

namespace segno {

void composite::consist_of(std::vector<part*> parts) {
    m_parts = std::move(parts);
    for (part** p : {&m_hovered, &m_pressed, &m_focused})
        if (std::ranges::find(m_parts, *p) == m_parts.end()) *p = nullptr;
}

float composite::step(passed t) {
    float next = m_scroll.step(t);
    for (part* p : m_parts) next = std::min(next, p->step(t));
    return next;
}

void composite::draw(painter& p, const paints& c) {
    const bool scrolls = m_scroll.most() > 0;
    if (scrolls) m_scroll.begin(p);
    {
        const painter::moved up(p, 1, 0, -m_scroll.y());
        const rect sight = p.in_sight();
        draw_words(p, c);
        for (part* one : m_parts)
            if (const rect& r = one->area(); r.bottom > sight.top && r.top < sight.bottom) one->draw(p, c);
    }
    if (scrolls) m_scroll.end(p, c);
}

// ---- Mouse ------------------------------------------------------------------------------------------------------------

void composite::hover(std::optional<point> at) {
    part* over = nullptr;
    if (at && !m_scroll.on_bar(*at))
        for (part* p : m_parts | std::views::reverse)
            if (inside(p->area(), inside_point(*at))) {
                over = p;
                break;
            }
    if (m_hovered && m_hovered != over) m_hovered->hover({});
    m_hovered = over;
    if (over) over->hover(inside_point(*at));
}

bool composite::press(point at, mouse_press c) {
    if (m_scroll.on_bar(at)) {
        m_scroll.grab(at);
        return m_on_bar = true;
    }
    hover(at);
    part* const over = m_hovered;
    if (!over) return false;
    const bool taken = over->press(inside_point(at), c);
    take_focus(*over);
    if (taken) m_pressed = over;
    return taken;
}

void composite::take_focus(part& over) {
    if (over.focused() < 0) return;
    if (m_focused && m_focused != &over) m_focused->focus(-1);
    m_focused = &over;
    over.show_ring(m_ring);
}

menu composite::menu_at(std::optional<point> at) {
    if (!at) return m_focused ? m_focused->menu_at({}) : menu{};
    hover(at);
    part* const over = m_hovered;
    if (!over) return {};
    menu made = over->menu_at(inside_point(*at));
    take_focus(*over);
    return made;
}

void composite::drag(point at) {
    if (m_on_bar) m_scroll.drag(at);
    else if (m_pressed) m_pressed->drag(inside_point(at));
}

void composite::release(point at) {
    m_on_bar = false;
    if (part* const p = std::exchange(m_pressed, nullptr)) p->release(inside_point(at));
}

void composite::cancel() {
    m_on_bar = false;
    if (part* const p = std::exchange(m_pressed, nullptr)) p->cancel();
}

void composite::wheel(float notches) {
    if (m_scroll.most() > 0) m_scroll.by(-notches * measure::scroll_notch);
    else if (m_hovered) m_hovered->wheel(notches);
}

bool composite::resizing() const {
    const part* const p = m_pressed ? m_pressed : m_hovered;
    return p && p->resizing();
}

hint composite::tip() const {
    hint now = m_hovered ? m_hovered->tip() : hint{};
    now.of.top -= m_scroll.y();
    now.of.bottom -= m_scroll.y();
    return now;
}

// ---- Keyboard ---------------------------------------------------------------------------------------------------------

int composite::stops() const {
    int n = 0;
    for (const part* p : m_parts) n += p->stops();
    return n;
}

std::pair<part*, int> composite::part_of(int stop) const {
    for (part* p : m_parts) {
        if (stop < 0) break;
        if (stop < p->stops()) return {p, stop};
        stop -= p->stops();
    }
    return {nullptr, -1};
}

void composite::focus(int stop) {
    const auto [to, its] = part_of(stop);
    if (m_focused && m_focused != to) m_focused->focus(-1);
    m_focused = to;
    if (!to) return;
    to->show_ring(m_ring);
    to->focus(its);
    show_focus();
}

int composite::focused() const {
    if (!m_focused || m_focused->focused() < 0) return -1;
    int n = m_focused->focused();
    for (const part* p : m_parts) {
        if (p == m_focused) break;
        n += p->stops();
    }
    return n;
}

rect composite::focus_place() const {
    if (!m_focused) return area();
    const rect r = m_focused->focus_place();
    return {r.left, r.top - m_scroll.y(), r.right, r.bottom - m_scroll.y()};
}

void composite::show_focus() {
    const rect r = m_focused->focus_place();
    const float top = m_scroll.area().top;
    m_scroll.show(r.top - top - measure::scroll_strip, r.bottom - top + measure::scroll_strip);
}

void composite::show_ring(bool on) {
    m_ring = on;
    if (m_focused) m_focused->show_ring(on);
}

bool composite::key(const key_press& k) {
    if (m_focused && m_focused->focused() >= 0 && m_focused->key(k)) {
        if (m_focused) show_focus(); // the key can have moved it, or have opened something
        return true;
    }
    if (!k.plain() || m_scroll.most() <= 0) return false;
    using measure::scroll_notch;
    switch (k.code) {
    case VK_UP: m_scroll.by(-scroll_notch / 2); return true;
    case VK_DOWN: m_scroll.by(scroll_notch / 2); return true;
    case VK_PRIOR: m_scroll.by(-m_scroll.page()); return true;
    case VK_NEXT: m_scroll.by(m_scroll.page()); return true;
    case VK_HOME: m_scroll.go(0); return true;
    case VK_END: m_scroll.go(m_scroll.most()); return true;
    default: return false;
    }
}

// ---- A screen reader --------------------------------------------------------------------------------------------------

spoken composite::told(int stop, int row) const {
    const auto [of, its] = part_of(stop);
    if (!of) return {};
    spoken made = of->told(its, row);
    made.id = std::to_string(of->number()) + '.' + std::to_string(its) + ' ' + made.id; // other parts can come before it
    rect& r = made.at;
    r.top -= m_scroll.y(), r.bottom -= m_scroll.y();
    if (m_scroll.most() > 0) r.top = std::max(r.top, m_scroll.area().top), r.bottom = std::min(r.bottom, m_scroll.area().bottom);
    if (r.bottom <= r.top) r = {};
    return made;
}

void composite::said(std::vector<said_words>& all) const {
    for (const part* p : m_parts) p->said(all);
}

void composite::use(int stop, int row) {
    if (const auto [of, its] = part_of(stop); of) of->use(its, row);
}

void composite::choose(int stop, int row) {
    const auto [of, its] = part_of(stop);
    if (!of) return;
    focus(stop);
    of->choose(its, row);
    show_focus();
}

void composite::set(int stop, double value) {
    if (const auto [of, its] = part_of(stop); of) of->set(its, value);
}

} // namespace segno