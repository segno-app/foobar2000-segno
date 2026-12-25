#include "ui/menu_view.h"

#include "look/measures.h"

#include <cmath>

namespace segno {

using namespace measure;

namespace {

constexpr wchar_t sign_star = 0xE735;

// A rating's words, which are drawn as the stars of the pages.
int stars_in(const std::wstring& words) { return !words.empty() && words.find_first_not_of(L'★') == words.npos ? static_cast<int>(words.size()) : 0; }
const std::wstring& at_end(const menu_item& i) { return i.keys.empty() ? i.about : i.keys; }
wchar_t small_letter(wchar_t c) { return static_cast<wchar_t>(reinterpret_cast<uintptr_t>(CharLowerW(reinterpret_cast<LPWSTR>(static_cast<uintptr_t>(c))))); }

} // namespace

menu_view::menu_view(const painter& p, const menu& m, bool at_side, std::wstring name, std::function<void(int)> used) : m_name(std::move(name)), m_used(std::move(used)) {
    float y = menu_side, words = 0, end = 0;
    for (const menu_item& i : m) {
        if (i.words.empty()) {
            m_lines.push_back(y + menu_line);
            y += 2 * menu_line + 1;
            continue;
        }
        m_rows.push_back({&i, y});
        y += menu_row;
        m_signs |= i.sign || !i.picture.empty() || i.checked;
        const int stars = stars_in(i.words);
        words = std::max(words, stars ? static_cast<float>(stars) * menu_star_step : p.text_width(type::body, i.words));
        if (!at_end(i).empty()) end = std::max(end, menu_keys_gap + p.text_width(type::minor, at_end(i)));
        if (!i.more.empty()) end = std::max(end, menu_keys_gap + menu_arrow);
    }
    const float wide = 2 * (menu_side + menu_row_side) + (m_signs ? sign + menu_sign_gap : 0) + words + end;
    m_size = {std::ceil(std::max(wide, at_side ? menu_side_least : menu_least)), y + menu_side};
    m_scroll.fades = false; // it does not stand on the page's ground
}

void menu_view::place(const rect& area) {
    part::place(area);
    m_scroll.place({area.left, area.top, area.right - scroll_bar_reach + scroll_bar_width, area.bottom}, m_size.height);
    turn(0);
}

// What is scrolled is there at once, and the bar of a menu that is too long stays.
void menu_view::turn(float notches) {
    m_scroll.by(-notches * menu_row * 3);
    m_scroll.step({0, true});
}

rect menu_view::all() const { return at(area().left, area().top - m_scroll.y(), width(area()), m_size.height); }

float menu_view::step(passed t) {
    m_light.go(lit() < 0 ? std::nullopt : std::optional(place_of(lit())), all());
    return m_light.step(t);
}

rect menu_view::place_of(int stop) const {
    const float top = area().top + m_rows[static_cast<size_t>(stop)].top - m_scroll.y();
    return {area().left + menu_side, top, area().right - menu_side, top + menu_row};
}

int menu_view::stop_at(point at) const {
    if (inside(area(), at) && !m_scroll.on_bar(at))
        for (int i = 0; i < stops(); ++i)
            if (inside(place_of(i), at)) return entry(i).can_be_used() ? i : -1;
    return -1;
}

int menu_view::next(int from, int by) const {
    const int n = stops();
    if (from < 0 && by < 0) from = 0;
    return n ? (from + by + n) % n : -1;
}

menu_view::match menu_view::with_letter(wchar_t c) const {
    match found;
    int count = 0;
    for (int i = 1, n = stops(); i <= n; ++i) {
        const int at = (std::max(focused(), -1) + i) % n;
        if (!entry(at).can_be_used() || small_letter(entry(at).words.front()) != small_letter(c)) continue;
        if (!count++) found.stop = at;
    }
    found.only = count == 1;
    return found;
}

void menu_view::focus(int stop) {
    part::focus(stop);
    if (stop < 0) return;
    const float top = m_rows[static_cast<size_t>(stop)].top;
    m_scroll.show(stop ? top - menu_side : 0, top + menu_row + menu_side);
    turn(0);
}

spoken menu_view::told(int stop, int) const {
    const menu_item& i = entry(stop);
    const int stars = stars_in(i.words);
    spoken made{.is = i.more.empty() ? spoken::role::item : spoken::role::submenu,
        .name = stars ? std::to_wstring(stars) + (stars == 1 ? L" star" : L" stars") : i.words + (i.about.empty() ? L"" : L", " + i.about),
        .keys = i.keys, .on = i.can_be_used(), .place = stop + 1, .of = stops()};
    if (!i.more.empty()) made.chosen = stop == m_open;
    else if (i.checked) made.chosen = true;
    const rect r = place_of(stop);
    made.at = {r.left, std::max(r.top, area().top), r.right, std::min(r.bottom, area().bottom)};
    if (height(made.at) <= 0) made.at = {};
    return made;
}

void menu_view::use(int stop, int) { m_used(stop); }

// ---- Drawing ----------------------------------------------------------------------------------------------------------

void menu_view::draw(painter& p, const paints& c) {
    m_scroll.begin(p);
    m_light.draw(p, c.plate, corner, all());
    for (const float y : m_lines) p.box(at(area().left + menu_side, area().top + y - m_scroll.y(), width(area()) - 2 * menu_side, 1), 0, c.over_edge);
    for (int i = 0; i < stops(); ++i)
        if (const rect r = place_of(i); r.bottom > area().top && r.top < area().bottom) draw_row(p, c, i);
    m_scroll.end(p, c);
}

void menu_view::draw_row(painter& p, const paints& c, int stop) const {
    constexpr wchar_t sign_check = 0xE73E, sign_more = 0xE76C;
    const menu_item& i = entry(stop);
    const rect r = place_of(stop);
    const bool on = i.can_be_used();
    const float y = centre(r).y;
    if (stop == m_open && stop != lit()) p.box(row_plate(r), corner, c.plate); // its menu stands beside it
    float left = r.left + menu_row_side, right = r.right - menu_row_side;
    if (m_signs) {
        const point middle{left + sign / 2, y};
        if (i.checked) p.icon(sign_check, middle, sign_back, on ? c.ink_button : c.ink_off);
        else if (!i.picture.empty()) p.picture(i.picture, at(left, y - sign / 2, sign, sign));
        else if (i.sign) p.icon(i.sign, middle, sign, on ? c.ink_button : c.ink_off);
        left += sign + menu_sign_gap;
    }
    if (!i.more.empty()) p.icon(sign_more, {right - menu_arrow / 2, y}, menu_arrow, c.ink_secondary), right -= menu_arrow + menu_keys_gap;
    if (const std::wstring& end = at_end(i); !end.empty()) {
        const float from = std::max(left, right - std::ceil(p.text_width(type::minor, end)));
        p.text(type::minor, end, {from, r.top, right, r.bottom}, on ? c.ink_secondary : c.ink_off, side::right);
        right = from - menu_keys_gap;
    }
    if (const int stars = stars_in(i.words)) {
        for (int n = 0; n < stars; ++n) p.icon(sign_star, {left + sign_back / 2 + static_cast<float>(n) * menu_star_step, y}, sign_back, c.ink);
        return;
    }
    p.text(type::body, i.words, {left, r.top, right, r.bottom}, on ? c.ink : c.ink_off);
}

} // namespace segno
