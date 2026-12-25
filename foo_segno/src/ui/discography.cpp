#include "ui/discography.h"

#include "look/measures.h"
#include "ui/facts.h"

#include <algorithm>
#include <utility>

namespace segno {

using namespace measure;

// Of a section, and of one album where no heading says it (design guide §8).
struct release_words {
    const wchar_t *all, *one;
};
static release_words words_of(release r) {
    switch (r) {
    case release::eps: return {L"EPs", L"EP"};
    case release::singles: return {L"Singles", L"Single"};
    case release::live: return {L"Live", L"Live"};
    case release::compilations: return {L"Compilations", L"Compilation"};
    case release::soundtracks: return {L"Soundtracks", L"Soundtrack"};
    case release::remixes: return {L"Remixes", L"Remix"};
    case release::demos: return {L"Demos", L"Demo"};
    case release::bootlegs: return {L"Bootlegs", L"Bootleg"};
    case release::interviews: return {L"Interviews", L"Interview"};
    case release::appears_on: return {L"Appears on", L"Appears on"};
    default: return {L"Albums", L""};
    }
}

void release_rows::show(std::vector<album> albums, const std::vector<segno::release>& sections, order o) {
    const std::string chosen = m_lines.empty() ? "" : album_of(m_chosen).id;
    m_albums = std::move(albums);
    m_by_year = o.by_year;
    m_lines.clear();
    m_chosen = 1;
    std::vector<int> every;
    for (int s = 0; s <= static_cast<int>(release::appears_on); ++s) {
        std::vector<int> these;
        for (size_t i = 0; i < m_albums.size(); ++i)
            if (static_cast<int>(sections[i]) == s) these.push_back(static_cast<int>(i));
        every.insert(every.end(), these.begin(), these.end());
        if (o.newest_first) std::ranges::reverse(these);
        if (!o.by_year) add(words_of(static_cast<segno::release>(s)).all, these, sections, chosen);
    }
    if (o.by_year) {
        std::ranges::stable_sort(every, {}, [this](int i) { return year_of(m_albums[static_cast<size_t>(i)]); });
        if (o.newest_first) std::ranges::reverse(every);
        add(L"Releases", every, sections, chosen);
    }
    if (m_hover.pointed().index >= static_cast<int>(m_lines.size())) m_hover.hover({});
    m_pressed = {}; // another album can have come into its place
}

void release_rows::add(const wchar_t* words, const std::vector<int>& these, const std::vector<segno::release>& sections, const std::string& chosen) {
    if (these.empty()) return;
    float y = m_lines.empty() ? release_first : m_lines.back().top + release_row + release_above;
    m_lines.push_back({.of = sections[static_cast<size_t>(these.front())], .words = words, .count = static_cast<int>(these.size()), .top = y});
    y += heading_line + release_below;
    for (const int i : these) {
        if (m_albums[static_cast<size_t>(i)].id == chosen) m_chosen = m_lines.size();
        m_lines.push_back({.album = i, .of = sections[static_cast<size_t>(i)], .top = y});
        y += release_row;
    }
}

// ---- Places -----------------------------------------------------------------------------------------------------------

float release_rows::lay(float left, float top, float wide) {
    const float high = m_lines.empty() ? 0 : m_lines.back().top + release_row;
    place({left - plate_out, top, left + wide + plate_out, top + high});
    return m_lines.empty() ? 0 : high + release_end;
}

rect release_rows::place_of(size_t i) const {
    const float top = area().top + m_lines[i].top;
    return {area().left, top, area().right, top + (m_lines[i].album < 0 ? heading_line : release_row)};
}

rect release_rows::cover_place(size_t i) const {
    const rect r = place_of(i);
    return at(r.left + plate_out + release_year + release_gap, centre(r).y - release_cover / 2, release_cover, release_cover);
}

rect release_rows::focus_place() const { return m_lines.empty() ? area() : place_of(m_chosen); }

cover_hover::target release_rows::find(point at) const {
    if (!inside(area(), at)) return {};
    const auto after = std::ranges::upper_bound(m_lines, at.y - area().top, {}, &line::top);
    if (after == m_lines.begin()) return {};
    const auto i = static_cast<size_t>(after - m_lines.begin() - 1);
    if (m_lines[i].album < 0 || !inside(place_of(i), at)) return {};
    const auto& l = m_tools.segno.live();
    return m_hover.find(l, cover_of(l, album_of(i), true), static_cast<int>(i), cover_place(i), at);
}

// ---- Mouse and keyboard -----------------------------------------------------------------------------------------------

void release_rows::hover(std::optional<point> at) {
    const auto on = at ? find(*at) : cover_hover::target{};
    m_hover.hover(on);
    m_light.go(on.index < 0 ? std::nullopt : std::optional(place_of(static_cast<size_t>(on.index))), area());
}

hint release_rows::tip() const {
    const auto i = static_cast<size_t>(m_hover.pointed().index);
    if (m_hover.pointed().index < 0 || m_lines[i].album < 0) return {}; // a heading: the list has changed under a mouse that rests
    const auto& l = m_tools.segno.live();
    return m_hover.tip(l, cover_of(l, album_of(i), true), cover_place(i));
}

bool release_rows::press(point at, mouse_press c) {
    m_pressed = find(at);
    if (!m_hover.press(m_pressed, c.twice)) return m_pressed = {}, true;
    if (m_pressed.index < 0) return false;
    m_chosen = static_cast<size_t>(m_pressed.index);
    m_drag.press(at, dragged_album(album_of(m_chosen)));
    return true;
}

void release_rows::release(point at) {
    m_drag.over();
    const auto down = std::exchange(m_pressed, {});
    if (down.index < 0 || find(at) != down) return;
    const album& of = album_of(static_cast<size_t>(down.index));
    if (down.on_play) m_do.play(of);
    else m_do.open(of);
}

menu release_rows::menu_at(std::optional<point> at) {
    if (m_lines.empty()) return {};
    const int of = at ? find(*at).index : static_cast<int>(m_chosen);
    return of < 0 ? menu{} : m_do.menu_of(album_of(static_cast<size_t>(of)));
}

void release_rows::go(int from, int by) {
    for (int i = from; i >= 0 && i < static_cast<int>(m_lines.size()); i += by)
        if (m_lines[static_cast<size_t>(i)].album >= 0) return void(m_chosen = static_cast<size_t>(i));
}

bool release_rows::key(const key_press& k) {
    if (!k.plain() || m_lines.empty()) return false;
    const int now = static_cast<int>(m_chosen), last = static_cast<int>(m_lines.size()) - 1;
    switch (k.code) {
    case VK_RETURN: m_do.open(album_of(m_chosen)); return true;
    case VK_UP: go(now - 1, -1); return true;
    case VK_DOWN: go(now + 1, 1); return true;
    case VK_HOME: go(0, 1); return true;
    case VK_END: go(last, -1); return true;
    default: return false;
    }
}

std::wstring release_rows::second_line(size_t i) const {
    const album& a = album_of(i);
    return joined({m_lines[i].of == release::appears_on ? a.artist_name : L"", a.duration ? long_length(a.duration) : L"", m_by_year ? words_of(m_lines[i].of).one : L""});
}

spoken release_rows::told(int, int row) const {
    const int count = static_cast<int>(m_lines.size());
    if (row < 0) return {.is = spoken::role::list, .name = L"Albums", .at = area(), .rows = count, .row = static_cast<int>(m_chosen)};
    const auto i = static_cast<size_t>(row);
    const line& one = m_lines[i];
    if (one.album < 0)
        return {.is = spoken::role::row, .id = "heading " + std::to_string(static_cast<int>(one.of)), .name = joined({one.words, number_of(one.count)}), .at = place_of(i), .on = false, .place = row + 1, .of = count};
    const album& a = album_of(i);
    const auto& l = m_tools.segno.live();
    return {.is = spoken::role::row, .id = a.id, .name = joined({a.name, year_of(a) ? std::to_wstring(year_of(a)) : L"", second_line(i), words_of_marks(l, cover_of(l, a, true))}),
        .at = place_of(i), .chosen = i == m_chosen, .place = row + 1, .of = count};
}

void release_rows::use(int, int row) {
    if (row >= 0 && m_lines[static_cast<size_t>(row)].album >= 0) m_do.open(album_of(static_cast<size_t>(row)));
}

void release_rows::choose(int, int row) {
    if (m_lines[static_cast<size_t>(row)].album >= 0) m_chosen = static_cast<size_t>(row);
}

// ---- Drawing ----------------------------------------------------------------------------------------------------------

void release_rows::draw(painter& p, const paints& c) {
    m_light.draw(p, c.row, row_corner, area());
    const rect sight = p.in_sight();
    const auto after = std::ranges::upper_bound(m_lines, sight.top - area().top, {}, &line::top) - m_lines.begin();
    for (auto i = static_cast<size_t>(std::max<ptrdiff_t>(0, after - 1)); i < m_lines.size() && place_of(i).top < sight.bottom; ++i) draw_row(p, c, i);
}

void release_rows::draw_row(painter& p, const paints& c, size_t i) const {
    const rect r = place_of(i), in{r.left + plate_out, r.top, r.right - plate_out, r.bottom};
    const line& one = m_lines[i];
    if (one.album < 0) {
        const float wide = p.text_width(type::shelf_title, one.words);
        p.text(type::shelf_title, one.words, in, c.ink);
        return p.text(type::body, number_of(one.count), {in.left + std::ceil(wide) + release_count_gap, in.top, in.right, in.bottom}, c.ink_secondary);
    }
    const album& a = album_of(i);
    const auto& l = m_tools.segno.live();
    const marked_cover cover = cover_of(l, a, true);
    if (year_of(a)) p.text(type::body, std::to_wstring(year_of(a)), {in.left, in.top, in.left + release_year, in.bottom}, c.accent_text);
    const rect picture = cover_place(i);
    m_hover.draw(p, c, picture, m_tools.covers, l, cover, static_cast<int>(i));
    const float left = picture.right + release_gap, middle = centre(r).y;
    const std::wstring second = second_line(i);
    const float up = second.empty() ? 11.f : 19.f;
    p.text(type::row_strong, a.name, {left, middle - up, in.right, middle - up + 22}, cover.now ? c.accent_text : c.ink);
    p.text(type::minor, second, {left, middle + 3, in.right, middle + 19}, c.ink_secondary);
    if (stop() == 0 && m_chosen == i) p.edge(row_plate(r), row_corner, focus_line, c.ink);
}

// ---- With the order, in a place of its own ----------------------------------------------------------------------------

discography::discography(const page_tools& t, release_rows::actions a) : m_tools(t), m_order(*this), m_rows(t, std::move(a)) { consist_of({&m_rows}); }

void discography::show(std::vector<album> albums, std::vector<segno::release> sections) {
    m_albums = std::move(albums);
    m_sections = std::move(sections);
    if (std::ranges::count_if(m_sections, [](segno::release r) { return r != release::appears_on; }) > 1) consist_of({&m_order, &m_rows});
    else consist_of({&m_rows});
    sort();
}

void discography::sort() {
    m_rows.show(m_albums, m_sections, {.newest_first = m_tools.memory.newest_first, .by_year = m_tools.by_year()});
    place(area());
}

void discography::place(const rect& r) {
    part::place(r);
    if (height(r) <= 0) return;
    const float left = r.left + plate_out, right = r.right - plate_out;
    const float high = m_rows.lay(left, r.top, right - left);
    m_order.lay(right, r.top + release_first + heading_line / 2);
    m_scroll.place({r.left, r.top, r.right - scroll_bar_reach / 2, r.bottom}, high);
}

float discography::order_button::lay(float right, float middle) {
    const float wide = flat_button_gap + order_sign + std::ceil(of.m_tools.paint.text_width(type::minor, word())) + 2 * order_side;
    const rect r{right + order_side - wide, middle - heading_line / 2, right + order_side, middle + heading_line / 2};
    place(r), m_buttons[0].at = r;
    return r.left;
}

void discography::order_button::draw(painter& p, const paints& c) {
    constexpr wchar_t sort_sign = 0xE8CB;
    const rect& r = m_buttons[0].at;
    draw_plate(p, c, 0, false);
    p.icon(sort_sign, {r.left + order_side + order_sign / 2, centre(r).y}, order_sign, c.ink_button);
    p.text(type::minor, word(), {r.left + order_side + order_sign + flat_button_gap, r.top, r.right - order_side, r.bottom}, c.ink_button);
}

void discography::order_button::pressed(int) {
    auto memory = of.m_tools.memory;
    memory.newest_first = !memory.newest_first;
    of.m_tools.remember(memory);
    of.sort();
}

} // namespace segno
