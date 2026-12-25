#include "ui/flyout.h"

#include "draw/ground.h"
#include "look/measures.h"
#include "ui/facts.h"

#include <cmath>

namespace segno {

using namespace measure;

// ---- Rows -------------------------------------------------------------------------------------------------------------

void flyout_rows::show(std::vector<flyout_row> rows) {
    const int had = focused();
    const std::string id = had < 0 ? "" : m_rows[static_cast<size_t>(had)].id;
    m_rows = std::move(rows);
    m_buttons.resize(m_rows.size());
    if (m_rows.empty()) m_light = {}; // what opens next is another list
    for (size_t i = 0; i < m_rows.size(); ++i) {
        m_buttons[i].on = static_cast<bool>(m_rows[i].run);
        if (had >= 0 && m_rows[i].id == id) focus(static_cast<int>(i));
    }
}

void flyout_rows::lay(float left, float top, float wide, float row, float picture, float end) {
    m_picture = picture, m_end = end;
    for (size_t i = 0; i < m_buttons.size(); ++i) m_buttons[i].at = at(left, top + static_cast<float>(i) * row, wide, row);
    place(at(left, top, wide, static_cast<float>(m_buttons.size()) * row));
}

float flyout_rows::step(passed t) {
    const float next = std::min(buttons::step(t), m_light.step(t));
    if (std::ranges::none_of(m_rows, &flyout_row::waits)) return next;
    m_turn = std::fmod(m_turn + t.seconds / sign_in_turn, 1.f);
    return t.at_once ? next : 0;
}

void flyout_rows::hover(std::optional<point> at) {
    buttons::hover(at);
    const auto on = std::ranges::find_if(m_buttons, [](const entry& b) { return b.hover.to > 0; });
    m_light.go(on == m_buttons.end() ? std::nullopt : std::optional(on->at), area());
}

int flyout_rows::first_stop() const {
    const auto chosen = std::ranges::find(m_rows, true, &flyout_row::checked);
    return chosen == m_rows.end() ? 0 : static_cast<int>(chosen - m_rows.begin());
}

// A command has only its words, and its keys at its end.
std::wstring flyout_rows::name_of(int index) const {
    const flyout_row& r = m_rows[static_cast<size_t>(index)];
    return m_aside_at_end ? r.words : joined({r.words, r.aside, without_ends(r.below), r.sign_words, r.tip, r.waits ? L"Starting" : L""});
}

spoken flyout_rows::told(int stop, int row) const {
    spoken made = buttons::told(stop, row);
    const flyout_row& r = m_rows[static_cast<size_t>(stop)];
    made.id = r.id;
    if (m_aside_at_end) made.keys = r.aside;
    else made.is = spoken::role::row, made.chosen = r.checked || r.lit, made.place = stop + 1, made.of = stops();
    return made;
}

rect flyout_rows::focus_place() const { return focused() < 0 ? area() : m_buttons[static_cast<size_t>(focused())].at; }

void flyout_rows::draw(painter& p, const paints& c) {
    constexpr wchar_t check = 0xE73E;
    m_light.draw(p, c.row, row_corner, area());
    for (size_t i = 0; i < m_rows.size(); ++i) {
        const flyout_row& one = m_rows[i];
        const rect& r = m_buttons[i].at;
        if (static_cast<int>(i) == stop()) p.edge(row_plate(r), row_corner, focus_line, c.ink);
        float left = r.left + flyout_row_side, right = r.right - flyout_row_side;
        if (one.picture) one.picture(p, c, {left, r.top, left + m_picture, r.bottom});
        if (m_picture > 0) left += m_picture + flyout_picture_gap;
        if (one.end) one.end(p, c, {r.right - m_end, r.top, r.right, r.bottom}), right = r.right - m_end - flyout_picture_gap;
        const float y = centre(r).y;
        if (one.checked || one.waits) {
            const point end{right - flyout_check / 2, y};
            if (one.waits) p.ring(end, flyout_check / 2, 2, 0.28f, c.ink, m_turn);
            else p.icon(check, end, flyout_check, c.ink);
            right -= flyout_check + flyout_picture_gap;
        }
        const colour& ink = !one.run ? c.ink_off : one.lit ? c.accent_text : c.ink;
        if (!one.below.empty()) {
            const float second = left + (one.below_sign ? sign_back + 6 : 0);
            if (one.below_sign) p.icon(one.below_sign, {left + sign_back / 2, y + 9}, sign_back, c.ink_secondary);
            p.text(type::minor, one.below, {second, y + 1, right, y + 17}, c.ink_secondary);
            if (one.sign) p.icon(one.sign, {left + row_sign / 2, y - 9}, row_sign, one.sign_away ? c.ink_secondary : c.accent), left += row_sign + row_sign_gap;
            p.text(one.lit ? type::strong : type::body, one.words, {left, y - 19, right, y + 1}, ink);
            continue;
        }
        const float aside = one.aside.empty() ? 0 : std::ceil(p.text_width(type::minor, one.aside));
        const float words = std::min(std::ceil(p.text_width(one.lit ? type::strong : type::body, one.words)), right - left - (aside > 0 ? aside + device_gap : 0));
        p.text(one.lit ? type::strong : type::body, one.words, {left, r.top, left + words, r.bottom}, ink);
        if (aside > 0) p.text(type::minor, one.aside, {left + words + device_gap, r.top, right, r.bottom}, one.run ? c.ink_secondary : c.ink_off, m_aside_at_end ? side::right : side::left);
    }
}

// ---- The flyout -------------------------------------------------------------------------------------------------------

flyout::flyout(std::function<void()> close)
    : m_close(std::move(close)), m_list([this](std::function<void()> run) { choose(std::move(run)); }), m_commands([this](std::function<void()> run) { choose(std::move(run)); }) {
    m_commands.asides_at_end();
}

std::wstring flyout::name() const { return joined({m_look.head, m_look.below, m_note}); }

spoken flyout::told(int stop, int row) const {
    spoken made = composite::told(stop, row);
    made.id = std::to_string(m_turn) + ' ' + made.id;
    return made;
}

void flyout::choose(std::function<void()> run) {
    m_close();
    run();
}

void flyout::open(const rect& from, bool above, flyout_look look, maker make) {
    ++m_turn;
    m_button = from;
    m_above = above;
    m_look = std::move(look);
    m_make = std::move(make);
    m_down = m_late = false;
    m_list.rows.show({}), m_commands.show({});
    fill();
}

void flyout::changed() {
    if (!seen()) return;
    if (m_down) m_late = true;
    else fill();
}

void flyout::fill() {
    m_late = false;
    auto now = m_make();
    m_note = std::move(now.note);
    m_list.rows.show(std::move(now.rows));
    m_commands.show(std::move(now.commands));
    consist_of({&m_list, &m_commands});
    lay();
}

void flyout::place(const rect& area) {
    part::place(area);
    if (seen()) lay();
}

void flyout::list::lay(const rect& area, const flyout_look& l) {
    place(area);
    const float high = static_cast<float>(rows.rows().size()) * l.row;
    // Its bar stands within the box, over the rows' free end.
    m_scroll.place({area.left, area.top, area.right - scroll_bar_reach + scroll_bar_width, area.bottom}, high);
    rows.lay(area.left, area.top, width(area), l.row, l.picture, l.end);
}

void flyout::lay() {
    const rect& all = area();
    const float head = flyout_top + flyout_head + (m_look.below.empty() ? 0 : flyout_below) + flyout_head_gap + (m_note.empty() ? 0 : flyout_below + flyout_note_gap);
    const bool commands = !m_commands.rows().empty();
    const float foot = (commands ? flyout_line + static_cast<float>(m_commands.rows().size()) * flyout_command : 0) + flyout_side;
    const float room = (m_above ? m_button.top - all.top : all.bottom - m_button.bottom) - flyout_away - flyout_edge;
    const float list = std::max(0.f, std::min({static_cast<float>(m_list.rows.rows().size()) * m_look.row, flyout_most, room - head - foot}));
    const float high = head + list + foot;
    const float left = std::round(std::clamp(centre(m_button).x - m_look.wide / 2, all.left + flyout_edge, std::max(all.left + flyout_edge, all.right - flyout_edge - m_look.wide)));
    m_box = at(left, m_above ? m_button.top - flyout_away - high : m_button.bottom + flyout_away, m_look.wide, high);
    const float inner = left + flyout_side, wide = m_look.wide - 2 * flyout_side;
    m_list.lay(at(inner, m_box.top + head, wide, list), m_look);
    m_line = commands ? m_box.top + head + list + std::floor(flyout_line / 2) : 0;
    m_commands.lay(inner, m_box.top + head + list + flyout_line, wide, flyout_command, sign, 0);
}

void flyout::draw_words(painter& p, const paints& c) {
    draw_over(p, c, m_box, flyout_corner);
    const float left = m_box.left + flyout_side + flyout_words, right = m_box.right - flyout_side - flyout_words;
    float y = m_box.top + flyout_top;
    p.text(type::strong, m_look.head, {left, y, right, y + flyout_head}, c.ink);
    y += flyout_head;
    if (!m_look.below.empty()) p.text(type::minor, m_look.below, {left, y, right, y + flyout_below}, c.ink_secondary), y += flyout_below;
    y += flyout_head_gap;
    if (!m_note.empty()) p.text(type::minor, m_note, {left, y, right, y + flyout_below}, c.ink_secondary);
    if (m_line > 0) p.box(at(m_box.left + flyout_side, m_line, width(m_box) - 2 * flyout_side, 1), 0, c.over_edge);
}

void flyout::hover(std::optional<point> at) { composite::hover(at && inside(m_box, *at) ? at : std::nullopt); }

bool flyout::press(point at, mouse_press c) {
    if (!inside(m_box, at)) return m_close(), false;
    m_down = true;
    composite::press(at, c);
    return true;
}

void flyout::release(point at) {
    m_down = false;
    composite::release(at); // which can close it
    if (m_late && seen()) fill();
}

void flyout::cancel() {
    m_down = false;
    composite::cancel();
    if (m_late && seen()) fill();
}

bool flyout::key(const key_press& k) {
    const int now = focused(), last = stops() - 1;
    if (k.plain() && last >= 0) {
        const int to = k.code == VK_DOWN ? std::min(now + 1, last) : k.code == VK_UP ? now < 0 ? last : std::max(now - 1, 0) : k.code == VK_HOME ? 0 : k.code == VK_END ? last : -1;
        if (to >= 0) return focus(to), true;
    }
    return composite::key(k);
}

} // namespace segno
