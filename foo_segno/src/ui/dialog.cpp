#include "ui/dialog.h"

#include "draw/ground.h"
#include "look/measures.h"
#include "ui/facts.h"

#include <cmath>

namespace segno {

using namespace measure;

dialog::dialog(const page_tools& t, std::function<void()> close, std::function<void(int)> take)
    : m_tools(t), m_close(std::move(close)),
      m_field(t, L"Name", L"", false, {.entered = [this] { run(); }, .escaped = [this] { m_close(); }, .clicked = [take] { take(0); }, .changed = [] {}}), m_answers(*this) {}

void dialog::open(question q) {
    ++m_turn;
    m_asked = std::move(q);
    m_fault.clear();
    m_open = true;
    m_waits = false;
    if (m_asked.field.empty()) consist_of({&m_answers});
    else {
        consist_of({&m_field, &m_answers});
        m_field.open(name());
    }
    place(area()); // before the text, so that the field shows its start
    if (!m_asked.field.empty()) m_field.text(m_asked.text), m_field.select_all();
}

std::wstring dialog::name() const {
    std::wstring all = m_asked.title;
    for (const auto& line : m_asked.lines) all = joined({all, line});
    return all;
}

spoken dialog::told(int stop, int row) const {
    spoken made = composite::told(stop, row);
    made.id = std::to_string(m_turn) + ' ' + made.id; // of this question
    return made;
}

void dialog::close() {
    ++m_turn;
    m_open = false;
    m_field.close();
}

std::wstring dialog::words() const { return without_ends(m_field.text()); }

void dialog::run() {
    if (!m_open || !can()) return;
    m_waits = true;
    m_fault.clear();
    m_field.lock(true);
    m_asked.run(words(), alive(), m_tools.arrives<outcome>(alive(), [this, turn = m_turn](outcome o) {
        if (turn != m_turn) return;
        if (o == outcome::done || !m_asked.fault) return m_close();
        m_waits = false;
        m_field.lock(false);
        m_fault = m_asked.fault(o);
    }));
}

bool dialog::press(point at, mouse_press c) {
    composite::press(at, c);
    return true; // beside it too: nothing behind it answers
}

bool dialog::key(const key_press& k) {
    if (k.code == VK_ESCAPE && k.plain()) return m_close(), true;
    return composite::key(k);
}

float dialog::step(passed t) {
    if (m_open && !m_asked.field.empty()) {
        const float y = m_box.top + dialog_side + dialog_title + static_cast<float>(m_asked.lines.size()) * dialog_line + dialog_apart + 20 + field_name_gap;
        m_field.show(at(m_box.left + dialog_side, y, width(m_box) - 2 * dialog_side, field_high), 0);
    }
    return composite::step(t);
}

void dialog::place(const rect& r) {
    part::place(r);
    if (!m_open || width(r) <= 0) return;
    const float wide = std::min(dialog_wide, width(r) - 2 * flyout_edge);
    const float field = m_asked.field.empty() ? 0 : 20 + field_name_gap + field_high + field_message - dialog_apart / 2;
    const float high = 2 * dialog_side + dialog_title + static_cast<float>(m_asked.lines.size()) * dialog_line + dialog_apart + field + button + (field > 0 ? dialog_apart / 2 : 0);
    m_box = at(std::round(centre(r).x - wide / 2), std::round(std::max(flyout_edge, centre(r).y - high / 2)), wide, high);
    m_answers.lay({m_box.left + dialog_side, m_box.bottom - dialog_side - button, m_box.right - dialog_side, m_box.bottom - dialog_side});
    m_scroll.place(r, height(r));
    dialog::step({0, false});
}

void dialog::draw_words(painter& p, const paints& c) {
    p.box(area(), 0, c.behind);
    draw_over(p, c, m_box, dialog_corner);
    const float left = m_box.left + dialog_side, right = m_box.right - dialog_side;
    float y = m_box.top + dialog_side - 4;
    p.text(type::title, m_asked.title, {left, y, right, y + dialog_title}, c.ink);
    y += dialog_title + 4;
    for (const auto& line : m_asked.lines) p.text(type::body, line, {left, y, right, y + dialog_line}, c.ink_secondary), y += dialog_line;
    if (m_fault.empty()) return;
    const float at = m_asked.field.empty() ? m_answers.area().top + button / 2 - 10 : m_field.area().bottom + 5;
    p.text(type::minor, m_fault, {left, at, m_asked.field.empty() ? m_answers.area().left - dialog_gap : right, at + 16}, c.fault);
}

void dialog::answers::lay(const rect& foot) {
    m_buttons[1].at = {foot.right - dialog_button, foot.top, foot.right, foot.bottom};
    m_buttons[0].at = {m_buttons[1].at.left - dialog_gap - dialog_button, foot.top, m_buttons[1].at.left - dialog_gap, foot.bottom};
    place({m_buttons[0].at.left, foot.top, foot.right, foot.bottom});
}

void dialog::answers::draw(painter& p, const paints& c) {
    const rect& r = m_buttons[0].at;
    const bool on = m_buttons[0].on = of.can();
    p.box(r, corner, on ? c.round : c.pill);
    draw_pointed(p, 0, r, corner, c.round_pointed);
    if (stop() == 0) p.edge(grown(r, 3), corner + 3, focus_line, c.ink);
    p.text(type::strong, of.m_asked.button, r, on ? c.on_round : c.ink_off, side::middle);
    p.box(m_buttons[1].at, corner, c.pill);
    draw_pointed(p, 1, m_buttons[1].at, corner, c.pill_pointed);
    if (stop() == 1) p.edge(m_buttons[1].at, corner, focus_line, c.ink);
    p.text(type::body, L"Cancel", m_buttons[1].at, c.ink, side::middle);
}

} // namespace segno
