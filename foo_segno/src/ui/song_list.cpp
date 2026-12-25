#include "ui/song_list.h"

#include "look/measures.h"
#include "ui/tiles.h"

#include <algorithm>
#include <utility>

namespace segno {

using namespace measure;

void song_list::show(std::vector<song_line> lines) {
    m_lines = std::move(lines);
    m_tops.assign(1, 0.f);
    for (const auto& l : m_lines) m_tops.push_back(m_tops.back() + height_of(l));
    m_pointed = -1;
    if (m_chosen >= static_cast<int>(m_lines.size())) m_chosen = -1;
}

void song_list::playing(std::optional<size_t> index, wchar_t playing_mark) {
    m_now = index;
    m_sign = playing_mark;
}

float song_list::height_of(const song_line& l) const {
    return l.of == song_line::kind::song ? m_look.row : l.of == song_line::kind::disc ? disc_row : l.of == song_line::kind::single ? queue_single : queue_album + queue_album_above;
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

int song_list::find(point at) const {
    if (!inside(area(), at)) return -1;
    const auto after = std::ranges::upper_bound(m_tops, at.y - area().top);
    const auto i = after - m_tops.begin() - 1;
    if (i < 0 || i >= static_cast<ptrdiff_t>(m_lines.size()) || m_lines[static_cast<size_t>(i)].of == song_line::kind::disc) return -1;
    return inside(place_of(static_cast<size_t>(i)), at) ? static_cast<int>(i) : -1;
}

bool song_list::press(point at, bool twice) {
    m_chosen = find(at);
    const auto before = std::exchange(m_clicked, std::nullopt);
    if (m_chosen < 0) return false;
    part::focus(0); // the arrow keys and Enter go on from here
    m_keys = false;
    m_clicked = m_lines[static_cast<size_t>(m_chosen)];
    if (twice && before == m_clicked) m_play(m_clicked->index);
    return false;
}

void song_list::focus(int stop) {
    part::focus(stop);
    m_keys = true;
    if (stop >= 0 && m_chosen < 0) choose(0, 1);
    if (stop < 0) m_chosen = -1;
}

void song_list::choose(int from, int by) {
    m_keys = true;
    for (int i = from; i >= 0 && i < static_cast<int>(m_lines.size()); i += by)
        if (m_lines[static_cast<size_t>(i)].of != song_line::kind::disc) {
            m_chosen = i;
            return;
        }
}

bool song_list::key(const key_press& k) {
    if (!k.plain() || m_lines.empty()) return false;
    const int last = static_cast<int>(m_lines.size()) - 1;
    switch (k.code) {
    case VK_RETURN:
        if (m_chosen < 0) return false;
        m_play(m_lines[static_cast<size_t>(m_chosen)].index);
        return true;
    case VK_UP: choose(m_chosen - 1, -1); return true;
    case VK_DOWN: choose(m_chosen + 1, 1); return true;
    case VK_HOME: choose(0, 1); return true;
    case VK_END: choose(last, -1); return true;
    default: return false;
    }
}

void song_list::draw(painter& p, const paints& c) {
    const rect sight = p.in_sight();
    const auto first = std::ranges::upper_bound(m_tops, sight.top - area().top) - m_tops.begin() - 1;
    for (auto i = static_cast<size_t>(std::max<ptrdiff_t>(0, first)); i < m_lines.size() && place_of(i).top < sight.bottom; ++i) draw_line(p, c, i);
}

void song_list::draw_line(painter& p, const paints& c, size_t i) const {
    const song_line& l = m_lines[i];
    const rect r = place_of(i);
    if (m_chosen == static_cast<int>(i)) p.box(r, corner, c.plate_on);
    else if (m_pointed == static_cast<int>(i)) p.box(r, corner, c.row);
    if (m_chosen == static_cast<int>(i) && m_keys && stop() == 0) p.edge(r, corner, focus_line, c.ink);

    const painter::moved strength(p, m_now && l.index < *m_now ? m_look.played : 1, 0, 0);
    const rect in{r.left + plate_out, r.top, r.right - plate_out, r.bottom};
    if (l.of == song_line::kind::disc) return p.text(type::strong, l.title, in, c.ink_secondary);
    const bool now = l.of != song_line::kind::album && m_now == l.index;
    const colour& ink = l.missing ? c.ink_off : now ? c.accent_text : c.ink;
    if (l.of == song_line::kind::song) {
        if (now) p.icon(m_sign, {in.left + row_sign / 2, centre(in).y}, row_sign, c.accent_text);
        else p.text(m_look.fine, l.number, {in.left, in.top, in.left + m_look.number, in.bottom}, c.ink_faint);
        p.text(now ? m_look.title_now : m_look.title, l.title, {in.left + m_look.number, in.top, in.right - m_look.length, in.bottom}, ink);
        p.text(m_look.fine, l.length, {in.right - m_look.length, in.top, in.right, in.bottom}, c.ink_faint, side::right);
        return;
    }
    const bool album = l.of == song_line::kind::album;
    const float side = album ? queue_cover : queue_single_cover, middle = centre(in).y;
    draw_picture(p, c, at(in.left, middle - side / 2, side, side), m_tools.covers, l.cover);
    float left = in.left + side + queue_cover_gap;
    const float right = album ? in.right : in.right - m_look.length;
    const float words = left;
    if (now) {
        p.icon(m_sign, {left + row_sign / 2, middle - 9}, row_sign, c.accent_text);
        left += row_sign + 6;
    }
    p.text(album ? type::strong : type::body, l.title, {left, middle - 18, right, middle + 1}, ink);
    p.text(type::minor, l.line, {words, middle + 1, right, middle + 17}, c.ink_secondary);
    if (!album) p.text(m_look.fine, l.length, {right, in.top, in.right, in.bottom}, c.ink_faint, side::right);
}

// ---- With a place of its own ------------------------------------------------------------------------------------------

void song_scroll::show(std::vector<song_line> lines, std::optional<size_t> now, wchar_t playing_mark, bool other_music) {
    const auto before = m_rows.playing_place();
    const bool along = before && in_sight(*before);
    m_rows.show(std::move(lines));
    m_rows.playing(now, playing_mark);
    lay();
    const auto place = m_rows.playing_place();
    if (other_music || (place && along && !in_sight(*place))) m_go_to_playing = true;
    lay();
}

bool song_scroll::in_sight(const rect& r) const {
    return r.top >= area().top + m_scroll.y() && r.bottom <= area().bottom + m_scroll.y();
}

void song_scroll::place(const rect& area) {
    part::place(area);
    lay();
}

void song_scroll::lay() {
    const rect& r = area();
    if (height(r) <= 0) return;
    const float high = m_rows.lay(r.left + plate_out, r.top, width(r) - 2 * plate_out);
    m_scroll.place({r.left, r.top, r.right - scroll_bar_reach / 2, r.bottom}, high);
    if (!m_go_to_playing) return;
    m_go_to_playing = false;
    if (const auto now = m_rows.playing_place(); now) m_scroll.jump(now->top - r.top - height(r) / 3);
}

} // namespace segno
