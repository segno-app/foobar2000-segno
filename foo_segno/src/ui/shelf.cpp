#include "ui/shelf.h"

#include "look/measures.h"

#include <cmath>

namespace segno {

using namespace measure;

shelf::shelf(const page_tools& t, std::wstring title, tiles::look l, tiles::actions a)
    : m_title(std::move(title)), m_title_width(std::ceil(t.paint.text_width(type::shelf_title, m_title))), m_with_names(!l.words),
      m_covers(t, [&] { return l.name = m_title, std::move(l); }(),
          {std::move(a.open), std::move(a.play), std::move(a.menu_of), std::move(a.drag_of), [this](int index) { name(index < 0 ? nullptr : &m_covers.all()[static_cast<size_t>(index)]); }}),
      m_arrows(*this) {}

void shelf::name(const tile* t) {
    m_name_leaves = t ? never : hover_rest;
    if (!t) return;
    m_name = t->name;
    m_name_seen.to = 1;
}

float shelf::lay(float left, float top, float wide) {
    if (m_covers.all().empty()) {
        consist_of({});
        place({left, top, left, top});
        return 0;
    }
    const float high = heading_line + heading_gap + m_covers.lay(left, top + heading_line + heading_gap, wide);
    m_arrows.place({left, top, left + wide, top + heading_line});
    m_arrows.show();
    if (parts().empty()) consist_of({&m_arrows, &m_covers});
    m_in = {left, top, left + wide, top + high};
    const rect& covers = m_covers.area();
    place({std::min(left, covers.left), top, std::max(m_in.right, covers.right), std::max(m_in.bottom, covers.bottom)}); // with the plates
    return high;
}

float shelf::step(passed t) {
    if (m_name_leaves < never && (m_name_leaves -= t.seconds) <= 0) {
        m_name_leaves = never;
        m_name_seen.to = 0;
    }
    return std::min({next_step(m_name_seen.step(t)), m_name_leaves, composite::step(t)});
}

void shelf::draw_words(painter& p, const paints& c) {
    const rect& r = m_in;
    p.text(type::shelf_title, m_title, {r.left, r.top, r.right, r.top + heading_line}, c.ink);
    if (!m_with_names || m_name_seen.x <= 0) return;
    const painter::moved faint(p, m_name_seen.x, 0, 0);
    p.text(type::body, m_name, {r.left + m_title_width + shelf_name_gap, r.top, r.right - 2 * turn_button - 2 * shelf_name_gap, r.top + heading_line}, c.ink_secondary);
}

void shelf::arrows::place(const rect& r) {
    part::place(r);
    const float right = r.right + turn_out;
    m_buttons[1].at = at(right - turn_button, r.top, turn_button, turn_button);
    m_buttons[0].at = at(right - 2 * turn_button - button_gap, r.top, turn_button, turn_button);
}

void shelf::arrows::show() {
    m_buttons[0].on = of.m_covers.can_turn(-1);
    m_buttons[1].on = of.m_covers.can_turn(1);
}

void shelf::arrows::draw(painter& p, const paints& c) {
    if (!m_buttons[0].on && !m_buttons[1].on) return; // all of it is seen
    constexpr wchar_t signs[] = {0xE76B, 0xE76C};
    for (int i = 0; i < 2; ++i) {
        const auto& b = m_buttons[i];
        draw_plate(p, c, i, false);
        p.icon(signs[i], centre(b.at), turn_sign, b.on ? c.ink_button : c.ink_off);
    }
}

void shelf::arrows::pressed(int index) {
    of.m_covers.turn(index ? 1 : -1);
    of.lay(of.m_in.left, of.m_in.top, width(of.m_in));
}

} // namespace segno
