#include "ui/root.h"

#include "ui/focus_order.h"

#include <algorithm>
#include <ranges>
#include <utility>

namespace segno {

void root::let_go() {
    cancel_press();
    if (m_hovered) m_hovered->hover({});
    m_hovered = nullptr;
}

void root::take_up(part& front) {
    if (const auto now = parts(); std::ranges::find(now, m_focused) == now.end()) {
        const bool had = has_keyboard() || m_waits;
        set_focus(nullptr, -1);
        if (had) go_into(front);
    }
    pointer(m_pointer);
}

void root::go_into(part& to) {
    set_focus(&to, -1);
    m_waits = true;
    go_to_first();
}

void root::go_to_first() {
    if (m_waits && m_focused->stops() > 0) set_focus(m_focused, m_focused->first_stop());
}

void root::go_over(part& over, bool with_keyboard) {
    let_go();
    with_keyboard |= has_keyboard();
    m_under = m_focused;
    m_under_stop = m_focused ? m_focused->focused() : -1;
    set_focus(&over, -1);
    if (with_keyboard) go_into(over);
}

void root::come_back() {
    let_go();
    const auto now = parts();
    set_focus(std::ranges::find(now, m_under) == now.end() ? nullptr : m_under, m_under_stop);
    m_under = nullptr;
    pointer(m_pointer);
}

float root::step_parts(passed t, std::span<part* const> all) {
    for (part* p : all) p->step(t);
    go_to_first();
    if (!m_pressed || m_carries) pointer(m_pointer);
    float next = never;
    for (part* p : all) next = std::min(next, p->step({0, t.at_once})); // no time, only the answer
    return next;
}

// ---- Mouse ------------------------------------------------------------------------------------------------------------

part* root::find(point at) {
    const auto all = parts();
    for (part* p : all | std::views::reverse)
        if (inside(p->area(), at)) return p;
    return nullptr;
}

void root::pointer(std::optional<point> at) {
    m_pointer = at;
    if (m_menu_open) return; // what it is for keeps its mark
    m_painter.look_at(at);
    if (m_carries) {
        if (at) carried(*at);
        return;
    }
    if (m_pressed) {
        if (at) m_pressed->drag(*at);
        if (at && m_carries) carried(*at);
        return;
    }
    if (!at || !m_rests || at->x != m_rests->x || at->y != m_rests->y) m_rests.reset();
    part* const over = at && !m_rests ? find(*at) : nullptr;
    if (m_hovered && m_hovered != over) m_hovered->hover({});
    m_hovered = over;
    if (over) over->hover(at);
}

void root::menu_open(bool is) {
    m_menu_open = is;
    if (is && m_hovered) m_hovered->menu_opened();
    if (!is && !m_pressed) pointer(m_pointer);
}

void root::used_at(point at) {
    const spot s = told_at(at);
    const rect in = s.stop >= 0 ? s.of->told(s.stop, s.row).at : rect{at.x, at.y, at.x, at.y};
    m_used = {in, s.stop >= 0 && s.row < 0 ? centre(in) : at};
}

void root::press(point at, mouse_press c) {
    cancel_press();
    m_rests.reset();
    pointer(at);
    used_at(at);
    pressed();
    part* const over = m_hovered;
    const int first = std::exchange(m_first_press, over ? over->number() : 0);
    if (c.twice && first != m_first_press) return; // the first one opened or closed something there: this one is not meant for it
    set_focus(over, -1);
    if (!over || !over->press(at, c)) return;
    // The press may have opened another page over this one. Then the drag and the release are not for the old one.
    if (const auto now = parts(); std::ranges::find(now, over) != now.end()) m_pressed = over;
}

void root::release(point at) {
    m_pointer = at;
    if (m_pressed) used_at(at);
    if (std::exchange(m_carries, false)) put_down(at);
    if (part* const p = std::exchange(m_pressed, nullptr)) p->release(at);
    pointer(m_pointer);
}

void root::carry() {
    let_go();
    m_carries = true;
}

void root::cancel_press() {
    if (std::exchange(m_carries, false)) put_down({});
    if (part* const p = std::exchange(m_pressed, nullptr)) p->cancel();
}

void root::wheel(float notches) {
    if (m_rests) m_rests.reset(), pointer(m_pointer);
    if (m_hovered) m_hovered->wheel(notches);
}

menu root::menu_at(std::optional<point>& at) {
    cancel_press();
    if (at) m_rests.reset(), pointer(at);
    part* const of = at ? m_hovered : has_keyboard() ? m_focused : nullptr;
    if (!of) return {};
    menu made = of->menu_at(at);
    if (!at) {
        const rect r = of->focus_place(), all = of->area();
        at = point{std::clamp(r.left, all.left, all.right), std::clamp(r.bottom, all.top, all.bottom)};
    } else if (of->focused() >= 0 && of != m_focused) { // the row under the mouse has it now
        if (m_focused) m_focused->focus(-1);
        m_focused = of;
        of->show_ring(m_keyboard);
    }
    m_used = {{at->x, at->y, at->x, at->y}, *at};
    return made;
}

bool root::resizing() const {
    const part* const p = m_pressed ? m_pressed : m_hovered;
    return p && p->resizing();
}

hint root::tip() const {
    if (m_pressed || m_carries || !m_pointer) return {};
    if (hint now = m_hovered ? m_hovered->tip() : hint{}; !now.words.empty()) return now;
    return {m_painter.cut_text(), m_painter.cut_place()};
}

// ---- Keyboard ---------------------------------------------------------------------------------------------------------

void root::set_focus(part* to, int stop) {
    m_waits = false;
    if (m_focused) m_focused->focus(-1);
    m_focused = to;
    if (!to) return;
    to->show_ring(m_keyboard);
    to->focus(stop);
}

void root::keyboard(bool here) {
    m_keyboard = here;
    if (m_focused) m_focused->show_ring(here);
}

void root::enter(bool back) {
    set_focus(nullptr, -1);
    tab(back);
}

bool root::tab(bool back) {
    const auto all = parts();
    std::vector<int> stops;
    for (const part* p : all) stops.push_back(p->stops());
    std::optional<focus_place> from;
    if (const auto at = std::ranges::find(all, m_focused); at != all.end()) from = focus_place{static_cast<int>(at - all.begin()), m_focused->focused()};
    auto next = next_focus(stops, from, back);
    if (!next && keeps_keyboard()) next = next_focus(stops, {}, back);
    set_focus(next ? all[next->part] : nullptr, next ? next->stop : -1);
    return next.has_value();
}

bool root::key(const key_press& k) {
    if (!has_keyboard()) return false;
    const rect r = m_focused->focus_place();
    m_used = {r, centre(r)};
    return give(*m_focused, k);
}

bool root::give(part& to, const key_press& k) {
    const auto chosen = [&to] { return std::pair(to.focused(), to.focused() < 0 ? -1 : to.told(to.focused()).row); };
    const auto before = chosen();
    const part* const had = m_focused;
    if (!to.key(k)) return false;
    if (m_focused == had && before != chosen()) m_rests = m_pointer, pointer(m_pointer);
    return true;
}

// ---- A screen reader --------------------------------------------------------------------------------------------------

// Of two that lie over each other the later one, as for the mouse.
root::spot root::told_at(point at) {
    const auto all = parts();
    for (part* of : all | std::views::reverse) {
        if (!inside(of->area(), at)) continue;
        for (int stop = of->stops(); stop-- > 0;) {
            const spoken s = of->told(stop);
            if (!s.is_told() || !inside(s.at, at)) continue;
            for (int row = 0; row < s.rows; ++row)
                if (inside(of->told(stop, row).at, at)) return {of, stop, row};
            return {of, stop};
        }
        return {of};
    }
    return {};
}

std::vector<said_words> root::said() {
    std::vector<said_words> all;
    for (const part* p : parts()) p->said(all);
    return all;
}

void root::go_to(part& to, int stop, int row) {
    cancel_press();
    set_focus(&to, stop);
    if (row >= 0) to.choose(stop, row);
}

void root::use(part& of, int stop, int row) {
    go_to(of, stop, row);
    const rect r = of.told(stop, row).at;
    m_used = {r, centre(r)};
    of.use(stop, row);
}

} // namespace segno
