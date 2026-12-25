#include "ui/tiles.h"

#include "draw/cover.h"
#include "look/measures.h"
#include "ui/playing.h"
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

void draw_picture(painter& p, const paints& c, const rect& r, pictures& covers, const cover_id& id) {
    const auto found = covers.find(id, width(r));
    if (found.seen < 1) draw_cover(p, c, r, nullptr, true);
    const painter::moved coming(p, found.seen, 0, 0);
    draw_cover(p, c, r, found.bits, !id.generated);
}

// As a picture with corners that make it a circle.
void draw_round(painter& p, const paints& c, const rect& r, pictures& covers, const cover_id& id) {
    const auto found = covers.find(id, width(r));
    if (!found.bits || found.seen < 1) draw_no_artist(p, c, r);
    if (found.bits) {
        const painter::moved coming(p, found.seen, 0, 0);
        p.picture(found.bits, r, width(r) / 2);
    }
    p.edge(r, width(r) / 2, p.hairline(), c.cover_edge);
}

void tiles::show(std::vector<tile> all, std::vector<heading> headings) {
    // The ones that are the same keep the mouse and the keyboard where they were.
    m_all = std::move(all);
    m_headings = std::move(headings);
    m_chosen = std::min(m_chosen, m_all.empty() ? 0 : m_all.size() - 1);
    if (m_pointed.index >= static_cast<int>(m_all.size())) m_pointed = {};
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

rect tiles::play_place(const rect& cover) const {
    const bool large = m_side >= cover_large;
    const float edge = large ? mark_edge_large : mark_edge, across = large ? play_on_cover_large : play_on_cover;
    return at(cover.left + edge, cover.bottom - edge - across, across, across);
}

bool tiles::has_play(const tile& t) const {
    if (t.round || m_side < cover_marked) return false;
    const auto& l = m_tools.segno.live();
    return !(is_playing_album(l, t.album_id) && l.state == live::state::playing); // it would do nothing
}

tiles::target tiles::find(point at) const {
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
    return {static_cast<int>(index), m_play.x > 0 && has_play(m_all[index]) && inside(play_place(place_of(index)), at)};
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
    const bool moving = m_way.step(t);
    float next = never;
    if (m_pointed.index >= 0 && m_rested < hover_rest) {
        m_rested += t.seconds;
        next = std::max(0.f, hover_rest - m_rested);
        if (next == 0) {
            m_play.to = 1;
            if (m_do.pointed) m_do.pointed(m_pointed.index);
        }
    }
    return std::min(next, next_step(m_play.step(t) || moving));
}

void tiles::hover(std::optional<point> at) {
    const target now = at ? find(*at) : target{};
    if (now.index != m_pointed.index) {
        m_rested = 0;
        m_play.jump(0);
        if (m_do.pointed && now.index < 0) m_do.pointed(-1);
    }
    m_pointed = now;
}

hint tiles::tip() const {
    if (!m_pointed.on_play) return {};
    const tile& t = m_all[static_cast<size_t>(m_pointed.index)];
    return {play_word(m_tools.segno.live(), t.album_id, t.left_in), play_place(place_of(static_cast<size_t>(m_pointed.index)))};
}

bool tiles::press(point at, mouse_press) {
    m_pressed = find(at);
    if (m_pressed.index >= 0) m_chosen = static_cast<size_t>(m_pressed.index);
    m_drag.press(at, m_pressed.index >= 0 && !m_pressed.on_play && m_do.drag_of ? std::optional(m_do.drag_of(m_chosen)) : std::nullopt);
    return m_pressed.index >= 0;
}

void tiles::release(point at) {
    const target down = std::exchange(m_pressed, {});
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
    if (m_do.pointed && (stop >= 0 || m_pointed.index < 0)) m_do.pointed(stop < 0 ? -1 : static_cast<int>(m_chosen));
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
    // What the marks on it say (design guide §4).
    const auto& l = m_tools.segno.live();
    const bool playing = is_playing_album(l, t.album_id);
    const std::wstring heard = t.heard >= heard_least ? L"Unfinished, " + std::to_wstring(std::lround(t.heard * 100)) + L" %" : L"";
    return {.is = spoken::role::row, .id = t.album_id.empty() ? t.other_id : t.album_id, .name = joined({t.name, t.line, playing ? playing_words(l) : heard, t.rating ? count_of(t.rating, L"star") : L""}),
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
    if (t.round) {
        draw_round(p, c, r, m_tools.covers, t.cover);
    } else {
        if (t.mosaic.size() < 4) draw_picture(p, c, r, m_tools.covers, t.cover);
        else draw_mosaic(p, c, r, m_tools.covers, t.mosaic);
        draw_marks(p, c, t, r, m_pointed.index == static_cast<int>(index));
    }
    if (m_look.words) {
        const float y = r.bottom + tile_words_gap;
        p.text(type::strong, t.name, {r.left, y, r.right, y + 19}, c.ink, t.round ? side::middle : side::left);
        p.text(type::minor, t.line, {r.left, y + 19, r.right, y + 35}, c.ink_secondary, t.round ? side::middle : side::left);
    }
    if (stop() == 0 && m_chosen == index)
        p.edge(grown(r, measure_ring), t.round ? m_side / 2 + measure_ring : cover_corner(m_side) + measure_ring, focus_line, c.ink);
}

// Square inside, so that only the whole has round corners: the ground's own colour would show between them.
void draw_mosaic(painter& p, const paints& c, const rect& r, pictures& covers, const std::vector<cover_id>& four) {
    const float half = width(r) / 2;
    p.box(r, cover_corner(width(r)), c.cover_tile);
    for (int i = 0; i < 4; ++i) {
        const auto found = covers.find(four[static_cast<size_t>(i)], half);
        if (!found.bits) continue;
        const painter::moved coming(p, found.seen, 0, 0);
        p.picture(found.bits, at(r.left + static_cast<float>(i % 2) * half, r.top + static_cast<float>(i / 2) * half, half, half), 0);
    }
}

// Which mark shows is decided here and nowhere else (design guide §4).
void tiles::draw_marks(painter& p, const paints& c, const tile& t, const rect& r, bool pointed) const {
    if (m_side < cover_marked) return;
    const bool large = m_side >= cover_large;
    const float edge = large ? mark_edge_large : mark_edge, across = large ? mark_large : mark;
    if (t.rating) {
        const rect box = at(r.right - edge - across, r.top + edge, across, across);
        const float round = large ? 5.6f : 4.5f;
        p.box(box, round, c.mark);
        p.edge(box, round, p.hairline(), c.cover_edge);
        p.text(large ? type::mark_large : type::mark, std::to_wstring(t.rating), box, c.mark_ink, side::middle);
    }
    const auto& l = m_tools.segno.live();
    const bool playing = is_playing_album(l, t.album_id), resuming = t.left_in && !playing;
    const float play_seen = pointed && has_play(t) ? m_play.x : 0;
    if (play_seen < 1 && (playing || t.heard >= heard_least)) {
        const point m{r.left + edge + across / 2, r.bottom - edge - across / 2};
        p.disc(m, across / 2, c.mark);
        p.ring(m, across / 2 - p.hairline() / 2, p.hairline(), 1, c.cover_edge);
        if (playing) p.icon(playing_sign(l), m, large ? 12.f : 10.f, c.mark_ink);
        else draw_ring(p, m, large ? 14.f : 12.f, 2.5f, t.heard, c.mark_ink, c.mark_track);
    }
    if (play_seen > 0) {
        const painter::moved coming(p, play_seen, 0, 0);
        const rect box = play_place(r);
        const point m = centre(box);
        p.disc(m, width(box) / 2, m_pointed.on_play ? c.play_pointed : c.play);
        p.ring(m, width(box) / 2 - p.hairline() / 2, p.hairline(), 1, c.cover_edge);
        if (resuming) draw_ring(p, m, large ? 30.f : 24.f, large ? 2.5f : 2.f, std::clamp(t.heard, 0.05f, 0.95f), c.mark_ink, c.play_track);
        constexpr wchar_t play = 0xF5B0;
        const float sign_high = large ? 14.f : 11.f;
        p.icon(play, {m.x + sign_high * 0.07f, m.y}, sign_high, c.mark_ink);
    }
}

} // namespace segno
