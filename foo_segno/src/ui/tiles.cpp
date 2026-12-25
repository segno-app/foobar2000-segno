#include "ui/tiles.h"

#include "look/measures.h"
#include "ui/facts.h"

#include <cmath>
#include <utility>

namespace segno {

using namespace measure;

std::vector<tile> tiles_of(std::span<const album> all, bool with_rating) {
    std::vector<tile> made;
    made.reserve(all.size());
    for (const album& a : all)
        made.push_back({.cover = a.cover, .name = a.name, .line = a.artist_name, .album_id = a.id, .rating = with_rating ? a.rating : 0,
            .heard = a.progress == progress::unfinished ? a.heard : 0, .left_in = left_in(a)});
    return made;
}

void tiles::show(std::vector<tile> all, std::vector<heading> headings) {
    // The ones that are the same keep the mouse and the keyboard where they were.
    m_all = std::move(all);
    m_headings = std::move(headings);
    m_chosen = std::min(m_chosen, m_all.empty() ? 0 : m_all.size() - 1);
    if (m_hover.pointed().index >= static_cast<int>(m_all.size())) m_hover.hover({});
    m_pressed = {};
}

// ---- Places -----------------------------------------------------------------------------------------------------------

float tiles::cell() const { return m_side + (m_look.words ? tile_words : 0); }
float tiles::row_gap() const { return m_look.words ? tile_row_gap : m_look.gap; }

float tiles::lay(float left, float top, float wide) {
    m_columns = static_cast<size_t>(std::max(1.f, std::ceil((wide + m_look.gap) / (m_look.most + m_look.gap))));
    m_side = std::max(1.f, (wide - m_look.gap * static_cast<float>(m_columns - 1)) / static_cast<float>(m_columns));
    if (m_look.rows) m_first = m_all.empty() ? 0 : std::min(m_first, m_all.size() - 1) / in_a_page() * in_a_page();

    const size_t end = m_look.rows ? std::min(m_all.size(), m_first + in_a_page()) : m_all.size();
    m_groups.clear();
    float y = top;
    const auto add = [&](size_t from, size_t to, const std::wstring& text) {
        if (from >= to) return;
        if (!m_groups.empty()) y += shelf_gap;
        m_groups.push_back({from, to, y, text});
        const float rows = std::ceil(static_cast<float>(to - from) / static_cast<float>(m_columns));
        y += (text.empty() ? 0 : heading_line + heading_gap) + rows * cell() + (rows - 1) * row_gap();
    };
    if (m_headings.empty()) add(m_first, end, L"");
    for (size_t i = 0; i < m_headings.size(); ++i)
        add(m_headings[i].start, i + 1 < m_headings.size() ? m_headings[i + 1].start : end, m_headings[i].text);
    place({left, top, left + wide, y});
    return y - top;
}

size_t tiles::group_of(size_t index) const {
    const auto after = std::ranges::upper_bound(m_groups, index, {}, &group::start);
    return after == m_groups.begin() ? 0 : static_cast<size_t>(after - m_groups.begin()) - 1;
}

rect tiles::place_of(size_t index) const {
    if (m_groups.empty()) return area();
    const group& g = m_groups[group_of(index)];
    const size_t in_group = index - std::min(index, g.start);
    const float top = g.top + (g.text.empty() ? 0 : heading_line + heading_gap);
    return at(area().left + static_cast<float>(in_group % m_columns) * (m_side + m_look.gap),
        top + static_cast<float>(in_group / m_columns) * (cell() + row_gap()), m_side, m_side);
}

marked_cover tiles::cover_at(size_t index) const {
    const tile& t = m_all[index];
    const auto& l = m_tools.segno.live();
    const bool now = t.round ? is_playing_artist(l, t.other_id) : t.album_id.empty() ? is_playing_playlist(l, t.other_id) : is_playing_album(l, t.album_id);
    return {.face = {t.cover, t.mosaic, t.round}, .now = now, .rating = t.rating, .heard = t.heard, .left_in = t.left_in, .plays = !t.round};
}

cover_hover::target tiles::find(point at) const {
    if (m_groups.empty() || !inside(area(), at)) return {};
    auto g = std::ranges::upper_bound(m_groups, at.y, {}, &group::top);
    if (g == m_groups.begin()) return {};
    --g;
    const float y = at.y - g->top - (g->text.empty() ? 0 : heading_line + heading_gap), x = at.x - area().left;
    if (y < 0) return {};
    const float across = m_side + m_look.gap, down = cell() + row_gap();
    const auto column = static_cast<size_t>(x / across), row = static_cast<size_t>(y / down);
    if (column >= m_columns || x - static_cast<float>(column) * across >= m_side || y - static_cast<float>(row) * down >= cell()) return {};
    const size_t index = g->start + row * m_columns + column;
    if (index >= g->end) return {};
    return m_hover.find(m_tools.segno.live(), cover_at(index), static_cast<int>(index), place_of(index), at);
}

void tiles::turn(int pages) {
    if (!can_turn(pages)) return;
    m_first = pages < 0 ? m_first - std::min(m_first, in_a_page()) : m_first + in_a_page();
    m_chosen = m_first;
    m_way_side = static_cast<float>(pages);
    m_way.jump(0);
    m_way.to = 1;
}

// ---- Time, mouse, keyboard --------------------------------------------------------------------------------------------

float tiles::step(passed t) {
    const bool rested = m_hover.rested();
    const float next = m_hover.step(t);
    if (!rested && m_hover.rested() && m_do.pointed) m_do.pointed(m_hover.pointed().index);
    return std::min(next, next_step(m_way.step(t)));
}

void tiles::hover(std::optional<point> at) {
    const cover_hover::target now = at ? find(*at) : cover_hover::target{};
    if (m_do.pointed && now.index < 0 && m_hover.pointed().index >= 0) m_do.pointed(-1);
    m_hover.hover(now);
}

hint tiles::tip() const {
    if (m_hover.pointed().index < 0) return {};
    const auto index = static_cast<size_t>(m_hover.pointed().index);
    return m_hover.tip(m_tools.segno.live(), cover_at(index), place_of(index));
}

bool tiles::press(point at, mouse_press c) {
    m_pressed = find(at);
    if (!m_hover.press(m_pressed, c.twice)) return m_pressed = {}, true;
    if (m_pressed.index >= 0) m_chosen = static_cast<size_t>(m_pressed.index);
    m_drag.press(at, m_pressed.index >= 0 && !m_pressed.on_play && m_do.drag_of ? std::optional(m_do.drag_of(m_chosen)) : std::nullopt);
    return m_pressed.index >= 0;
}

void tiles::release(point at) {
    const cover_hover::target down = std::exchange(m_pressed, {});
    if (down.index < 0 || find(at) != down) return;
    if (down.on_play && m_do.play) m_do.play(static_cast<size_t>(down.index));
    else if (!down.on_play) m_do.open(static_cast<size_t>(down.index));
}

menu tiles::menu_at(std::optional<point> at) {
    const int of = at ? find(*at).index : m_all.empty() ? -1 : static_cast<int>(m_chosen);
    return of < 0 || !m_do.menu_of ? menu{} : m_do.menu_of(static_cast<size_t>(of));
}

void tiles::focus(int stop) {
    part::focus(stop);
    if (m_look.rows && stop >= 0 && (m_chosen < m_first || m_chosen >= m_first + in_a_page())) m_chosen = m_first;
    if (m_do.pointed && (stop >= 0 || m_hover.pointed().index < 0)) m_do.pointed(stop < 0 ? -1 : static_cast<int>(m_chosen));
}

bool tiles::key(const key_press& k) {
    if (!k.plain() || m_all.empty()) return false;
    const auto [from, end] = shown();
    const group& g = m_groups[group_of(m_chosen)];
    const size_t column = (m_chosen - g.start) % m_columns;
    size_t to = m_chosen;
    switch (k.code) {
    case VK_RETURN:
        m_do.open(m_chosen);
        return true;
    case VK_LEFT: to = m_chosen > from ? m_chosen - 1 : m_chosen; break;
    case VK_RIGHT: to = std::min(m_chosen + 1, end - 1); break;
    case VK_UP:
        if (m_chosen >= g.start + m_columns) to = m_chosen - m_columns;
        else if (&g != &m_groups.front()) { // the last row of the group above, in the same column or before it
            const group& up = *(&g - 1);
            const size_t last_row = up.start + (up.end - up.start - 1) / m_columns * m_columns;
            to = std::min(last_row + column, up.end - 1);
        } else return false; // the page scrolls
        break;
    case VK_DOWN:
        if (m_chosen + m_columns < g.end) to = m_chosen + m_columns;
        else if ((g.end - 1 - g.start) / m_columns > (m_chosen - g.start) / m_columns) to = g.end - 1;
        else if (&g != &m_groups.back()) to = std::min((&g + 1)->start + column, (&g + 1)->end - 1);
        else return false;
        break;
    case VK_HOME: to = from; break;
    case VK_END: to = end - 1; break;
    default: return false;
    }
    m_chosen = to;
    if (m_do.pointed) m_do.pointed(static_cast<int>(to));
    return true;
}

spoken tiles::told(int, int row) const {
    const auto [from, end] = shown();
    const int count = static_cast<int>(end - from);
    if (row < 0) return {.is = spoken::role::list, .name = m_look.name, .at = area(), .rows = count, .row = std::clamp(static_cast<int>(m_chosen) - static_cast<int>(from), 0, count - 1)};
    const size_t index = from + static_cast<size_t>(row);
    const tile& t = m_all[index];
    return {.is = spoken::role::row, .id = t.album_id.empty() ? t.other_id : t.album_id, .name = joined({t.name, t.line, words_of_marks(m_tools.segno.live(), cover_at(index))}),
        .at = place_of(index), .chosen = index == m_chosen, .place = row + 1, .of = count};
}

void tiles::use(int, int row) {
    if (row >= 0) m_do.open(shown().first + static_cast<size_t>(row));
}

void tiles::choose(int, int row) {
    m_chosen = shown().first + static_cast<size_t>(row);
    if (m_do.pointed) m_do.pointed(static_cast<int>(m_chosen));
}

// ---- Drawing ----------------------------------------------------------------------------------------------------------

void tiles::draw(painter& p, const paints& c) {
    const painter::moved coming(p, m_way.x, m_way_side * page_shift * (1 - m_way.x), 0);
    const rect sight = p.in_sight();
    for (const group& g : m_groups) {
        if (g.top >= sight.bottom) break;
        const float top = g.top + (g.text.empty() ? 0 : heading_line + heading_gap), down = cell() + row_gap();
        if (!g.text.empty() && g.top + heading_line > sight.top) p.text(type::shelf_title, g.text, {area().left, g.top, area().right, g.top + heading_line}, c.accent_text);
        const auto above = static_cast<size_t>(std::max(0.f, (sight.top - top) / down));
        for (size_t i = g.start + above * m_columns; i < g.end && place_of(i).top < sight.bottom; ++i) draw_tile(p, c, i);
    }
}

void tiles::draw_tile(painter& p, const paints& c, size_t index) {
    const tile& t = m_all[index];
    const rect r = place_of(index);
    const auto& l = m_tools.segno.live();
    const marked_cover cover = cover_at(index);
    m_hover.draw(p, c, r, m_tools.covers, l, cover, static_cast<int>(index));
    if (m_look.words) {
        const float y = r.bottom + tile_words_gap;
        // An artist has no mark on the picture, so the playing sign stands before the name.
        draw_name(p, c, l, type::strong, t.name, {r.left, y, r.right, y + 19}, t.round && cover.now, c.ink, t.round ? side::middle : side::left);
        p.text(type::minor, t.line, {r.left, y + 19, r.right, y + 35}, c.ink_secondary, t.round ? side::middle : side::left);
    }
    if (stop() == 0 && m_chosen == index) draw_cover_focus(p, c, r, t.round);
}

} // namespace segno
