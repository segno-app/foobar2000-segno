#include "ui/buttons.h"

#include "look/measures.h"

#include <utility>

namespace segno {

float buttons::step(passed t) {
    float next = never;
    for (auto& b : m_buttons) next = std::min(next, next_step(b.hover.step(t)));
    return next;
}

int buttons::find(point at) const {
    for (size_t i = 0; i < m_buttons.size(); ++i)
        if (m_buttons[i].on && inside(m_buttons[i].at, at)) return static_cast<int>(i);
    return -1;
}

void buttons::hover(std::optional<point> at) {
    // While one is pressed, only that one answers.
    const int over = at ? find(*at) : -1;
    for (int i = 0; i < stops(); ++i) m_buttons[i].hover.to = i == over && (m_down < 0 || m_down == i) ? 1.f : 0.f;
}

hint buttons::tip() const {
    for (int i = 0; i < stops(); ++i)
        if (m_buttons[i].hover.to > 0) {
            const std::wstring words = words_of(i), keys = keys_of(i);
            return {words.empty() || keys.empty() ? words : words + L" (" + keys + L")", m_buttons[i].at};
        }
    return {};
}

bool buttons::press(point at, mouse_press) {
    m_down = find(at);
    return m_down >= 0;
}

void buttons::release(point at) {
    const int down = std::exchange(m_down, -1);
    if (down >= 0 && find(at) == down) pressed(down);
}

bool buttons::key(const key_press& k) {
    if (!k.plain() || (k.code != VK_SPACE && k.code != VK_RETURN) || stop() < 0) return false;
    if (m_buttons[stop()].on) pressed(stop());
    return true;
}

spoken buttons::told(int stop, int) const {
    const auto& b = m_buttons[stop];
    return {.is = spoken::role::button, .name = name_of(stop), .keys = keys_of(stop), .at = b.at, .on = b.on};
}

spoken buttons::told_tab(int index, bool marked, int place, int of) const {
    spoken made = buttons::told(index);
    made.is = spoken::role::tab;
    made.chosen = marked;
    made.place = place, made.of = of;
    return made;
}

void buttons::use(int stop, int) {
    if (m_buttons[stop].on) pressed(stop);
}

void buttons::draw_plate(painter& p, const paints& c, int index, bool chosen) const {
    const auto& b = m_buttons[index];
    if (chosen) p.box(b.at, measure::corner, c.plate_on);
    draw_pointed(p, index, b.at, measure::corner, c.plate);
    if (index == stop()) p.edge(b.at, measure::corner, measure::focus_line, c.ink);
}

void buttons::draw_pointed(painter& p, int index, const rect& r, float corner, const colour& c) const {
    if (m_buttons[index].hover.x <= 0) return;
    const painter::moved faint(p, m_buttons[index].hover.x, 0, 0);
    p.box(r, corner, c);
}

void buttons::draw_tab(painter& p, const paints& c, int index, const wchar_t* word, bool marked) const {
    using namespace measure;
    const rect& r = m_buttons[index].at;
    draw_plate(p, c, index, false);
    p.text(marked ? type::strong : type::body, word, r, marked ? c.ink : c.ink_secondary, side::middle);
    if (marked) p.box(at(centre(r).x - mark_width / 2, r.bottom - mark_up - mark_height, mark_width, mark_height), mark_height / 2, c.accent);
}

} // namespace segno
