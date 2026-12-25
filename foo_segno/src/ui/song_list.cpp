#include "ui/song_list.h"

#include "look/measures.h"
#include "ui/facts.h"
#include "ui/playing.h"
#include "ui/result_tiles.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>
#include <utility>

namespace segno {

using namespace measure;

std::vector<float> song_list::tops_of(const std::vector<song_line>& lines) const {
    std::vector<float> tops{0.f};
    tops.reserve(lines.size() + 1);
    for (const auto& l : lines) tops.push_back(tops.back() + height_of(l));
    return tops;
}

void song_list::show(std::vector<song_line> lines, bool glides) {
    std::vector<float> tops = tops_of(lines);
    if (lines != m_lines) {
        m_play_pressed = {}; // another song can have come into its place
        if (glides && !m_lines.empty()) glide(lines, tops);
        else m_glide.finish();
    }
    keep_selection(lines);
    m_lines = std::move(lines);
    m_tops = std::move(tops);
    if (m_hover.pointed().index >= static_cast<int>(m_lines.size())) m_hover.hover({});
    m_select_later = -1;
}

// Nothing tells two entries with the same song apart: the nearest one is meant. When there are fewer of them than before, it can be the
// one that was selected that is gone, and no other one is meant.
void song_list::keep_selection(const std::vector<song_line>& next) {
    std::vector<bool> selected(next.size());
    const auto same = [](const song_line& a, const song_line& b) {
        return a.is_song() == b.is_song() && (a.is_song() ? a.song_id == b.song_id : a.of == b.of && a.title == b.title);
    };
    const auto place_in_next = [&](size_t line, bool taken_too) {
        std::optional<size_t> best;
        const auto as_this = [&](const song_line& l) { return same(l, m_lines[line]); };
        if (std::ranges::count_if(next, as_this) < std::ranges::count_if(m_lines, as_this)) return best;
        const auto away = [line](size_t i) { return i > line ? i - line : line - i; };
        for (size_t i = 0; i < next.size(); ++i)
            if (same(next[i], m_lines[line]) && (taken_too || !selected[i]) && (!best || away(i) < away(*best))) best = i;
        return best;
    };
    if (next != m_lines) {
        for (size_t i = 0; i < m_lines.size(); ++i)
            if (m_selected[i])
                if (const auto to = place_in_next(i, false)) selected[*to] = true;
        // The one after a removed row has the keyboard next.
        std::optional<size_t> chosen;
        for (size_t i = static_cast<size_t>(std::max(0, m_chosen)); m_chosen >= 0 && !chosen && i < m_lines.size(); ++i) chosen = place_in_next(i, true);
        m_chosen = chosen ? static_cast<int>(*chosen) : std::min(m_chosen, static_cast<int>(next.size()) - 1);
        m_selected = std::move(selected);
        m_from = static_cast<size_t>(std::max(0, m_chosen));
    }
}

// The same song twice: the first of them is the first one's row. A song that turns between a cover row and a number row keeps gliding.
void song_list::glide(const std::vector<song_line>& next, const std::vector<float>& tops) {
    const auto name = [](const song_line& l) {
        return std::tuple(l.is_song() ? song_line::kind::song : l.of, l.is_song() ? l.song_id : "", l.is_song() ? L"" : l.title);
    };
    std::multimap<std::tuple<song_line::kind, std::string, std::wstring>, size_t> before;
    for (size_t i = 0; i < m_lines.size(); ++i) before.emplace(name(m_lines[i]), i);
    std::vector<size_t> was;
    for (const auto& l : next) {
        const auto found = before.lower_bound(name(l));
        const bool stays = found != before.end() && found->first == name(l);
        was.push_back(stays ? found->second : row_glide::none);
        if (stays) before.erase(found);
    }
    m_glide.change(was, tops, m_tops);
    m_before = m_lines;
}

std::array<float, 4> song_list::bar_heights() const {
    std::array<float, 4> h{};
    for (size_t b = 0; b < 4; ++b) h[b] = bars_min + (bars_max - bars_min) * m_bars[b];
    return h;
}

float song_list::step(passed t) {
    const float next = m_glide.moves() ? m_glide.step(t) : never;
    if (!m_glide.moves()) m_before.clear();
    float bars_next = never;
    if (m_look.bars && m_now) {
        const auto& l = m_tools.segno.live();
        const bool here = !device_of(l);
        const bool playing_here = here && l.state == live::state::playing;
        if (!here) {
            m_bars = {};
        } else if (t.at_once) {
            m_bars = playing_here ? std::array<float, 4>{9.f / 18.f, 14.f / 18.f, 11.f / 18.f, 6.f / 18.f} : std::array<float, 4>{};
        } else if (m_bars_in_sight) {
            std::array<float, 4> to{};
            if (playing_here) m_tools.segno.levels(to);
            bool any_up = false;
            for (size_t b = 0; b < 4; ++b) {
                float& s = m_bars[b];
                if (to[b] > s) s += (to[b] - s) * std::min(1.f, bars_up * t.seconds);
                else s = std::max(to[b], s - bars_down * t.seconds);
                if (s > 0.001f) any_up = true;
                else s = 0.f;
            }
            if (playing_here || any_up) bars_next = 0;
        }
    }
    return std::min({next, bars_next, m_hover.step(t), m_light.step(t)});
}

void song_list::playing(std::optional<size_t> index, wchar_t playing_mark) {
    m_now = index;
    m_sign = playing_mark;
}

float song_list::height_of(const song_line& l) const {
    return l.of == song_line::kind::song ? m_look.row : l.of == song_line::kind::disc ? disc_row : l.of == song_line::kind::single ? m_look.single : queue_album + queue_album_above;
}

float song_list::lay(float left, float top, float wide) {
    const float high = m_tops.empty() ? 0 : m_tops.back();
    place({left - plate_out, top, left + wide + plate_out, top + high});
    return high;
}

rect song_list::place_of(size_t i) const {
    if (i + 1 >= m_tops.size()) return area();
    const float above = m_lines[i].of == song_line::kind::album ? queue_album_above : 0;
    return {area().left, area().top + m_tops[i] + above, area().right, area().top + m_tops[i + 1]};
}

std::optional<rect> song_list::playing_place() const {
    for (size_t i = 0; m_now && i < m_lines.size(); ++i)
        if (m_lines[i].of != song_line::kind::album && m_lines[i].index == *m_now) return place_of(i);
    return {};
}

float song_list::line_from(float y) const {
    const auto after = std::ranges::upper_bound(m_tops, y);
    return after == m_tops.begin() ? 0 : *(after - 1);
}

int song_list::find(point at) const {
    if (!inside(area(), at)) return -1;
    const auto after = std::ranges::upper_bound(m_tops, at.y - area().top);
    const auto i = after - m_tops.begin() - 1;
    if (i < 0 || i >= static_cast<ptrdiff_t>(m_lines.size()) || m_lines[static_cast<size_t>(i)].of == song_line::kind::disc) return -1;
    return inside(place_of(static_cast<size_t>(i)), at) ? static_cast<int>(i) : -1;
}

marked_cover song_list::cover_of(const song_line& l) const {
    return {.face = {l.cover}, .now = is_now(l), .plays = l.is_song() && !l.missing, .pauses = true};
}

rect song_list::cover_place(const song_line& l, const rect& r) const {
    const float side = l.of == song_line::kind::album ? queue_cover : m_look.cover;
    return at(r.left + plate_out, centre(r).y - side / 2, side, side);
}

// Up to the edge of the row's plate.
rect song_list::number_place(const rect& r) const { return {r.left, r.top, r.left + plate_out + m_look.number, r.bottom}; }

cover_hover::target song_list::target_at(point at) const {
    const int line = find(at);
    if (line < 0) return {};
    const auto i = static_cast<size_t>(line);
    const song_line& l = m_lines[i];
    if (l.of != song_line::kind::song) return m_hover.find(m_tools.segno.live(), cover_of(l), line, cover_place(l, place_of(i)), at);
    return {line, !l.missing && m_hover.coming(line) > 0 && inside(number_place(place_of(i)), at)}; // until ▶ is there, a click selects
}

void song_list::hover(std::optional<point> at) {
    const auto on = at ? target_at(*at) : cover_hover::target{};
    m_hover.hover(on);
    m_light.go(on.index < 0 ? std::nullopt : std::optional(place_of(static_cast<size_t>(on.index))), area());
}

hint song_list::tip() const {
    if (m_hover.pointed().index < 0) return {};
    const auto i = static_cast<size_t>(m_hover.pointed().index);
    const song_line& l = m_lines[i];
    if (l.of != song_line::kind::song) return m_hover.tip(m_tools.segno.live(), cover_of(l), cover_place(l, place_of(i)));
    return m_hover.pointed().on_play ? hint{play_word(m_tools.segno.live(), cover_of(l)), number_place(place_of(i))} : hint{};
}

// ---- What is selected -------------------------------------------------------------------------------------------------

std::pair<size_t, size_t> song_list::songs_of(size_t line) const {
    if (m_lines[line].is_song()) return {line, line + 1};
    size_t end = line + 1;
    while (end < m_lines.size() && m_lines[end].of == song_line::kind::song) ++end;
    return {line + 1, end};
}

bool song_list::is_selected(size_t line) const {
    const auto [from, to] = songs_of(line);
    for (size_t i = from; i < to; ++i)
        if (!m_selected[i]) return false;
    return from < to;
}

void song_list::select(size_t line, bool more, bool range) {
    const bool on = !(more && is_selected(line));
    if (!more) m_selected.assign(m_lines.size(), false);
    auto [from, to] = songs_of(line);
    if (range) from = std::min(from, songs_of(m_from).first), to = std::max(to, songs_of(m_from).second);
    else m_from = line;
    for (size_t i = from; i < to; ++i) m_selected[i] = on && m_lines[i].is_song();
}

bool song_list::forget_selection() {
    const bool any = std::ranges::find(m_selected, true) != m_selected.end();
    m_selected.assign(m_lines.size(), false);
    return any;
}

void song_list::select_chosen(bool album) {
    if (m_chosen < 0 || std::ranges::find(m_selected, true) != m_selected.end()) return;
    choose(!album && !m_lines[static_cast<size_t>(m_chosen)].is_song() ? m_chosen + 1 : m_chosen, 1, false);
}

std::vector<service::queue_row> song_list::rows_of(size_t line) const {
    if (m_lines[line].is_song() && m_selected[line]) return selected();
    std::vector<service::queue_row> rows;
    const auto [from, to] = songs_of(line);
    for (size_t i = from; i < to; ++i) rows.push_back({m_lines[i].index, m_lines[i].song_id});
    return rows;
}

std::vector<service::queue_row> song_list::selected() const {
    std::vector<service::queue_row> rows;
    for (size_t i = 0; i < m_lines.size(); ++i)
        if (m_selected[i]) rows.push_back({m_lines[i].index, m_lines[i].song_id});
    return rows;
}

std::vector<const song*> song_list::songs_from(const std::vector<song>& all, size_t line) const {
    std::vector<const song*> songs;
    for (const auto& row : rows_of(line)) songs.push_back(&all[row.index]);
    return songs;
}

std::optional<song_list::gap> song_list::gap_at(float y) const {
    if (m_lines.empty()) return {};
    const auto after = std::ranges::upper_bound(m_tops, y - area().top) - m_tops.begin();
    const auto i = static_cast<size_t>(std::clamp<ptrdiff_t>(after - 1, 0, static_cast<ptrdiff_t>(m_lines.size()) - 1));
    const rect r = place_of(i);
    const size_t before = m_lines[i].index + (m_lines[i].is_song() && y >= centre(r).y ? 1 : 0);
    const auto first = std::ranges::find(m_lines, before, &song_line::index); // its album's heading, when it begins there
    return gap{before, first == m_lines.end() ? r.bottom : place_of(static_cast<size_t>(first - m_lines.begin())).top};
}

// ---- Mouse and keyboard -----------------------------------------------------------------------------------------------

bool song_list::press(point at, mouse_press c) {
    cover_hover::target target = target_at(at);
    if (c.ctrl || c.shift) target.on_play = false; // more songs are being selected
    m_play_pressed = {};
    if (!m_hover.press(target, c.twice)) return true;
    if (target.on_play) { // it does not select; the song can be dragged from there too
        m_clicked.reset();
        m_play_pressed = target;
        m_drag.press(at, m_do.drag_of ? std::optional(m_do.drag_of(static_cast<size_t>(target.index))) : std::nullopt);
        return true;
    }
    const int line = target.index;
    const auto before = std::exchange(m_clicked, std::nullopt);
    m_chosen = line;
    m_select_later = -1;
    if (line < 0) {
        forget_selection();
        const auto disc = std::ranges::upper_bound(m_tops, at.y - area().top) - m_tops.begin() - 1; // its heading is dragged, not selected
        if (!m_do.drag_of || disc < 0 || disc >= static_cast<ptrdiff_t>(m_lines.size()) || m_lines[static_cast<size_t>(disc)].of != song_line::kind::disc) return false;
        m_drag.press(at, m_do.drag_of(static_cast<size_t>(disc)));
        return true;
    }
    part::focus(0); // the arrow keys and Enter go on from here
    m_keys = false;
    m_clicked = m_lines[static_cast<size_t>(line)];
    if (c.twice && before == m_clicked) return m_do.play(*m_clicked), false;
    if (!c.ctrl && !c.shift && is_selected(static_cast<size_t>(line))) m_select_later = line;
    else select(static_cast<size_t>(line), c.ctrl, c.shift);
    m_drag.press(at, m_do.drag_of && is_selected(static_cast<size_t>(line)) ? std::optional(m_do.drag_of(static_cast<size_t>(line))) : std::nullopt);
    return true;
}

void song_list::release(point at) {
    m_drag.over();
    if (const auto down = std::exchange(m_play_pressed, {}); down.on_play) {
        if (target_at(at) != down) return;
        return press_play(m_lines[static_cast<size_t>(down.index)]);
    }
    if (const int line = std::exchange(m_select_later, -1); line >= 0) select(static_cast<size_t>(line), false, false);
}

void song_list::press_play(const song_line& l) {
    if (is_now(l)) go_on(m_tools.segno);
    else m_do.play(l);
}

menu song_list::menu_at(std::optional<point> at) {
    const int line = at ? find(*at) : m_chosen;
    if (line < 0 || !m_do.menu_of) return {};
    if (at) {
        part::focus(0);
        m_keys = false;
        m_chosen = line;
    }
    if (!is_selected(static_cast<size_t>(line))) select(static_cast<size_t>(line), false, false); // what the menu is for
    return m_do.menu_of(static_cast<size_t>(line));
}

void song_list::focus(int stop) {
    part::focus(stop);
    m_keys = true;
    if (stop >= 0 && m_chosen < 0) choose(0, 1, false);
}

void song_list::choose(int from, int by, bool range) {
    m_keys = true;
    for (int i = from; i >= 0 && i < static_cast<int>(m_lines.size()); i += by)
        if (m_lines[static_cast<size_t>(i)].of != song_line::kind::disc) {
            m_chosen = i;
            return select(static_cast<size_t>(i), false, range);
        }
}

bool song_list::key(const key_press& k) {
    if (k.ctrl || k.alt || m_lines.empty()) return false;
    const int last = static_cast<int>(m_lines.size()) - 1;
    switch (k.code) {
    case VK_RETURN:
        if (m_chosen < 0 || k.shift) return false;
        m_do.play(m_lines[static_cast<size_t>(m_chosen)]);
        return true;
    case VK_ESCAPE: return !k.shift && forget_selection();
    case VK_UP: choose(m_chosen - 1, -1, k.shift); return true;
    case VK_DOWN: choose(m_chosen + 1, 1, k.shift); return true;
    case VK_HOME: choose(0, 1, k.shift); return true;
    case VK_END: choose(last, -1, k.shift); return true;
    default: return false;
    }
}

spoken song_list::told(int, int row) const {
    const int count = static_cast<int>(m_lines.size());
    if (row < 0) return {.is = spoken::role::list, .name = L"Songs", .at = area(), .rows = count, .row = m_chosen};
    const auto i = static_cast<size_t>(row);
    const song_line& l = m_lines[i];
    spoken made{.is = spoken::role::row, .id = std::to_string(static_cast<int>(l.of)) + ' ' + std::to_string(l.index) + ' ' + l.song_id, .name = joined({l.title, l.best ? opens_with_enter : L"", l.line, l.length, is_now(l) ? playing_words(m_tools.segno.live()) : L"", l.missing ? L"Not in the library" : L""}),
        .at = place_of(i), .on = l.of != song_line::kind::disc, .place = row + 1, .of = count};
    if (made.on) made.chosen = is_selected(i);
    return made;
}

void song_list::use(int, int row) {
    if (row >= 0 && m_lines[static_cast<size_t>(row)].of != song_line::kind::disc) press_play(m_lines[static_cast<size_t>(row)]);
}

// ---- Drawing ----------------------------------------------------------------------------------------------------------

void song_list::draw_with(painter& p, const paints& c, std::optional<size_t> now_row) const {
    const rect sight = p.in_sight();
    m_light.draw(p, c.row, row_corner, area());
    if (!m_glide.moves()) {
        const auto first = std::ranges::upper_bound(m_tops, sight.top - area().top) - m_tops.begin() - 1;
        for (auto i = static_cast<size_t>(std::max<ptrdiff_t>(0, first)); i < m_lines.size() && place_of(i).top < sight.bottom; ++i)
            draw_line(p, c, m_lines[i], place_of(i), static_cast<int>(i), now_row);
        return;
    }
    const auto draw_at = [&](const song_line& l, rect r, float down, float strength, int i) {
        if (r.top + down >= sight.bottom || r.bottom + down <= sight.top) return;
        const painter::moved way(p, strength, 0, down);
        draw_line(p, c, l, r, i, now_row);
    };
    for (const auto& one : m_glide.left()) {
        const song_line& l = m_before[one.row];
        const float above = l.of == song_line::kind::album ? queue_album_above : 0;
        draw_at(l, {area().left, area().top + above, area().right, area().top + height_of(l)}, one.top, one.seen.x, gone);
    }
    for (size_t i = 0; i < m_lines.size(); ++i) draw_at(m_lines[i], place_of(i), m_glide.aside(i), m_glide.strength(i), static_cast<int>(i));
}

void song_list::draw_bars(painter& p, float left, float foot, const colour& col) const {
    for (size_t b = 0; b < 4; ++b) {
        const float high = bars_min + (bars_max - bars_min) * m_bars[b];
        p.box(at(left + bars_first + static_cast<float>(b) * bars_pitch, foot - high, bars_width, high), bars_corner, col);
    }
}

void song_list::draw_line(painter& p, const paints& usual, const song_line& l, const rect& r, int i, std::optional<size_t> now_row) const {
    const bool selected = i >= 0 && l.of != song_line::kind::disc && is_selected(static_cast<size_t>(i));
    const rect plate = row_plate(r);
    paints c = usual;
    if (selected) c.ink_secondary = c.ink_faint = c.ink;
    if (l.best) draw_best(p, c, plate);
    if (selected) {
        p.box(plate, row_corner, c.row_chosen);
        p.box(at(r.left + row_mark_in, centre(r).y - row_mark_high / 2, row_mark, row_mark_high), row_mark / 2, c.accent);
    }
    if (i >= 0 && m_chosen == i && (m_keys || !selected) && stop() == 0) p.edge(plate, row_corner, focus_line, c.ink);

    const bool past = now_row && l.index < *now_row;
    const painter::moved strength(p, !m_look.played_ink && past ? m_look.played : 1, 0, 0);
    const rect in{r.left + plate_out, r.top, r.right - plate_out, r.bottom};
    if (l.of == song_line::kind::disc) return p.text(type::strong, l.title, in, c.ink_secondary);
    const bool now = i >= 0 && l.is_song() && now_row == l.index;
    const colour& ink = l.missing ? c.ink_off : now ? c.accent_text : (m_look.played_ink && past) ? c.ink_secondary : c.ink;
    if (l.of == song_line::kind::song) {
        draw_number(p, c, l, r, i, now);
        const float words = in.left + m_look.number + (m_look.bars ? m_look.cover_gap : 0);
        const float right = in.right - m_look.length;
        const type title_t = now ? m_look.title_now : m_look.title;
        p.text(title_t, l.title, {words, in.top, right, in.bottom}, ink);
        if (m_look.bars && !l.line.empty()) {
            const float after = words + std::ceil(p.text_width(title_t, l.title));
            if (after < right) p.text(m_look.fine, L" \x00B7 " + l.line, {after, in.top, right, in.bottom}, c.ink_secondary);
        }
        p.text(m_look.fine, l.length, {right, in.top, in.right, in.bottom}, c.ink_faint, side::right);
        return;
    }
    const bool album = l.of == song_line::kind::album;
    const auto& live_now = m_tools.segno.live();
    const float middle = centre(in).y;
    const rect cov = cover_place(l, r);
    const float words = cov.right + m_look.cover_gap;
    const float end = in.right - (l.best ? return_sign + result_side : 0);
    const float right = album ? in.right : end - m_look.length;
    if (m_look.bars && !album) {
        const float corner_of = m_look.cover_corner > 0 ? m_look.cover_corner : cover_corner(width(cov));
        {
            const painter::moved cov_fade(p, past ? played_cover : 1.f, 0, 0);
            draw_picture(p, c, cov, m_tools.covers, {l.cover}, corner_of);
        }
        const float play = (!l.missing && i >= 0) ? m_hover.coming(i) : 0.f;
        if (now) {
            p.box(cov, corner_of, c.cover_bars);
            if (play < 1) {
                const painter::moved fade(p, 1 - play, 0, 0);
                if (device_of(live_now)) p.icon(playing_sign(live_now), centre(cov), sign, c.mark_ink);
                else draw_bars(p, cov.left, r.top + bars_foot_cover, c.mark_ink);
            }
            if (play > 0) {
                const painter::moved fade(p, play, 0, 0);
                draw_play_sign(p, centre(cov), 14, live_now.state == live::state::playing, c.mark_ink);
            }
        } else if (play > 0) {
            const painter::moved fade(p, play, 0, 0);
            p.box(cov, corner_of, c.cover_dim);
            draw_play_sign(p, centre(cov), 14, false, c.mark_ink);
        }
        p.text(now ? m_look.title_now : m_look.title, l.title, {words, middle - 19, right, middle + 1}, ink);
        p.text(m_look.fine, l.line, {words, middle + 1, right, middle + 19}, c.ink_secondary);
        p.text(m_look.fine, l.length, {right, in.top, end, in.bottom}, c.ink_faint, side::right);
        return;
    }
    auto cover = cover_of(l);
    cover.now = now;
    m_hover.draw(p, c, cov, m_tools.covers, live_now, cover, i);
    draw_name(p, c, live_now, album ? type::strong : type::body, l.title, {words, middle - 18, right, middle + 1}, now, ink);
    p.text(type::minor, l.line, {words, middle + 1, right, middle + 17}, c.ink_secondary);
    if (!album) p.text(m_look.fine, l.length, {right, in.top, end, in.bottom}, c.ink_faint, side::right);
}

// The number, the playing sign, dancing bars, or ▶ under the mouse, which comes as on a cover.
void song_list::draw_number(painter& p, const paints& c, const song_line& l, const rect& row, int i, bool now) const {
    const rect r = number_place(row);
    const rect col{r.left + plate_out, r.top, r.right, r.bottom};
    const point middle = m_look.center_number ? centre(col) : point{col.left + row_sign / 2, centre(col).y};
    const auto& live_now = m_tools.segno.live();
    const float play = (l.missing || i < 0) ? 0 : m_hover.coming(i);
    if (play < 1) {
        const painter::moved fade(p, 1 - play, 0, 0);
        if (now && m_look.bars) {
            if (device_of(live_now)) p.icon(playing_sign(live_now), middle, sign, c.ink_secondary);
            else draw_bars(p, col.left, row.top + bars_foot_number, c.accent);
        } else if (now) {
            p.icon(m_sign, middle, row_sign, playing_ink(live_now, c));
        } else {
            p.text(m_look.fine, l.number, col, c.ink_faint, m_look.center_number ? side::middle : side::left);
        }
    }
    if (play <= 0) return;
    const painter::moved fade(p, play, 0, 0);
    draw_play_sign(p, middle, m_look.bars ? 14.f : row_play, now && live_now.state == live::state::playing, m_hover.pointed().on_play ? c.ink : c.ink_secondary);
}

// ---- With a place of its own ------------------------------------------------------------------------------------------

void song_scroll::show(std::vector<song_line> lines, std::optional<size_t> now, wchar_t playing_mark, bool other_music) {
    // A change strictly above what is in sight shifts the scroll by the same height without gliding rows in sight.
    if (!other_music && m_scroll.y() > 0 && height(area()) > 0 && lines != m_rows.lines() && !m_rows.lines().empty()) {
        const auto& old_lines = m_rows.lines();
        const auto old_tops = m_rows.tops_of(old_lines);
        const float top_vis = m_scroll.y(), bot_vis = m_scroll.y() + height(area());
        size_t vis_from = old_lines.size(), vis_to = 0;
        for (size_t i = 0; i < old_lines.size(); ++i) {
            if (old_tops[i + 1] > top_vis && old_tops[i] < bot_vis) {
                vis_from = std::min(vis_from, i);
                vis_to = std::max(vis_to, i + 1);
            }
        }
        if (vis_from < vis_to) {
            const size_t len = vis_to - vis_from;
            for (size_t k = 0; k + len <= lines.size(); ++k) {
                bool match = true;
                for (size_t j = 0; j < len && match; ++j)
                    match = lines[k + j].of == old_lines[vis_from + j].of && lines[k + j].song_id == old_lines[vis_from + j].song_id && lines[k + j].title == old_lines[vis_from + j].title;
                if (!match) continue;
                const auto new_tops = m_rows.tops_of(lines);
                const float dy = new_tops[k] - old_tops[vis_from];
                if (std::abs(dy) > 0.5f) {
                    const auto before = m_rows.playing_place();
                    const bool along = before && in_sight(*before);
                    m_rows.show(std::move(lines), false);
                    m_rows.playing(now, playing_mark);
                    lay();
                    m_scroll.jump(m_scroll.y() + dy);
                    const auto place = m_rows.playing_place();
                    if (place && along && !in_sight(*place)) m_go_to_playing = true, m_jump_to_playing = false, lay();
                    m_rows.bars_in_sight(playing_visible());
                    return;
                }
                break;
            }
        }
    }
    const auto before = m_rows.playing_place();
    const bool along = before && in_sight(*before);
    m_rows.show(std::move(lines), !other_music);
    m_rows.playing(now, playing_mark);
    lay();
    const auto place = m_rows.playing_place();
    if (other_music) m_go_to_playing = true, m_jump_to_playing = true;
    else if (place && along && !in_sight(*place)) m_go_to_playing = true, m_jump_to_playing = false;
    lay();
}

bool song_scroll::in_sight(const rect& r) const {
    const float cut = (m_scroll.fades && m_scroll.y() < m_scroll.most() - 0.5f) ? std::min(m_scroll.fade_bottom, height(area()) * 0.4f) : 0.f;
    return r.top >= area().top + m_scroll.y() && r.bottom <= area().bottom + m_scroll.y() - cut;
}

bool song_scroll::playing_visible() const {
    const auto p = m_rows.playing_place();
    return p && p->bottom > area().top + m_scroll.y() && p->top < area().bottom + m_scroll.y();
}

void song_scroll::place(const rect& area) {
    part::place(area);
    lay();
}

float song_scroll::step(passed t) {
    m_rows.bars_in_sight(playing_visible());
    const float next = composite::step(t);
    m_rows.bars_in_sight(playing_visible());
    return next;
}

void song_scroll::draw_with(painter& p, const paints& c, std::optional<size_t> now_row) {
    const bool scrolls = m_scroll.most() > 0;
    if (scrolls) m_scroll.begin(p);
    {
        const painter::moved up(p, 1, 0, -m_scroll.y());
        const rect sight = p.in_sight();
        if (const rect& r = m_rows.area(); r.bottom > sight.top && r.top < sight.bottom) m_rows.draw_with(p, c, now_row);
    }
    if (scrolls) m_scroll.end(p, c);
}

void song_scroll::lay() {
    const rect& r = area();
    if (height(r) <= 0) return;
    const float high = m_rows.lay(r.left + plate_out, r.top, width(r) - 2 * plate_out);
    m_scroll.place({r.left, r.top, r.right - scroll_bar_reach / 2, r.bottom}, high);
    if (m_go_to_playing) {
        m_go_to_playing = false;
        if (const auto now = m_rows.playing_place(); now) {
            const float target = std::clamp(m_rows.line_from(now->top - r.top - height(r) / 3), 0.f, m_scroll.most());
            if (m_jump_to_playing) {
                m_scroll.jump(target);
            } else {
                if (std::abs(target - m_scroll.y()) > 2 * height(r)) m_scroll.jump(target + (m_scroll.y() < target ? -height(r) : height(r)));
                m_scroll.go(target);
            }
        }
    }
    m_rows.bars_in_sight(playing_visible());
}

} // namespace segno
