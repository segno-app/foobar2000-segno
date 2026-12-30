#include "ui/queue_list.h"

#include "look/measures.h"
#include "ui/facts.h"
#include "ui/menus.h"
#include "ui/queue_lines.h"

#include <ranges>

namespace segno {

using namespace measure;

static dragged dragged_rows(const page_tools& t, const song_list& list, size_t line) {
    const auto& of = list.lines()[line];
    dragged made{.rows = list.rows_of(line), .title = of.title, .face = {of.cover}};
    if (of.is_song() && made.rows.size() > 1) made.title = count_of(static_cast<int>(made.rows.size()), L"song");
    const auto& entries = t.segno.live().entries; // a song in an album's block has no cover of its own to show
    if (const size_t first = made.rows.empty() ? entries.size() : made.rows.front().index; first < entries.size() && entries[first].song) made.face.cover = entries[first].song->cover;
    return made;
}

queue_list::queue_list(const page_tools& t, song_list::look l)
    : song_scroll(t, l, {.play = [&t, this](const song_line& line) { if (m_on_play) m_on_play(); t.segno.jump_to({line.index, line.song_id}); },
                            .menu_of = [&t, this](size_t line) { return queue_menu(t, m_rows, line); },
                            .drag_of = [&t, this](size_t line) { return dragged_rows(t, m_rows, line); }}),
      m_tools(t) {}

static std::vector<std::string> songs_in(const live& l) {
    std::vector<std::string> all;
    for (const auto& e : l.entries) all.push_back(e.song_id);
    return all;
}

void queue_list::show(std::vector<song_line> lines, std::optional<size_t> now, wchar_t sign_of, bool other_music) {
    song_scroll::show(std::move(lines), now, sign_of, other_music);
    if (!m_removed) return;
    const auto songs = songs_in(m_tools.segno.live());
    if (songs == m_removed->before) return; // it is still to come
    if (songs == m_removed->after) m_rows.select_chosen(m_removed->album);
    m_removed.reset(); // or somebody else has changed it
}

told queue_list::answered() {
    m_waits = true;
    return m_tools.arrives<outcome>(alive(), [this](outcome) { m_waits = false; }); // a line for the user comes by itself
}

// ---- What the mouse carries -------------------------------------------------------------------------------------------

std::string queue_list::id_at(size_t row) const {
    for (const auto& l : m_rows.lines())
        if (l.is_song() && l.index == row) return l.song_id;
    const auto& all = m_tools.segno.live().entries; // it is beyond the part that is shown
    return row < all.size() ? all[row].song_id : "";
}

static bool stays(const std::vector<service::queue_row>& rows, size_t gap) {
    return !rows.empty() && rows.back().index - rows.front().index + 1 == rows.size() && index_in_gap(rows, gap) == rows.front().index;
}

void queue_list::carry(std::optional<point> at, const dragged& what) {
    m_over = at;
    m_gap = at ? m_rows.gap_at(std::clamp(at->y, area().top, area().bottom) + m_scroll.y()) : std::nullopt;
    if (m_gap && stays(what.rows, m_gap->before)) m_gap.reset();
    if (!m_gap) return;
    m_before = m_gap->before ? id_at(m_gap->before - 1) : "";
    m_after = id_at(m_gap->before);
}

void queue_list::drop(const dragged& what) {
    const auto gap = std::exchange(m_gap, std::nullopt);
    m_over.reset();
    if (!gap) return;
    if (!what.rows.empty()) move(what.rows, gap->before);
    else m_tools.segno.insert_at(what.of, {gap->before, m_before, m_after}, alive(), answered());
}

float queue_list::step(passed t) {
    const float next = song_scroll::step(t);
    if (!m_over || m_scroll.most() <= 0) return next;
    const float above = area().top + scroll_strip - m_over->y, below = m_over->y - (area().bottom - scroll_strip);
    const float by = above > 0 && m_scroll.y() > 0 ? -1.f : below > 0 && m_scroll.y() < m_scroll.most() ? 1.f : 0.f;
    if (by == 0) return next;
    m_scroll.by(by * drop_scroll * t.seconds);
    return 0;
}

void queue_list::draw_with(painter& p, const paints& c, std::optional<size_t> now_row) {
    song_scroll::draw_with(p, c, now_row);
    if (!m_gap) return;
    const float y = std::clamp(m_gap->line - m_scroll.y(), area().top + drop_line, area().bottom - drop_line);
    p.box({area().left + plate_out, y - drop_line / 2, area().right - plate_out, y + drop_line / 2}, drop_line / 2, c.accent);
}

// ---- The keyboard, and the edits --------------------------------------------------------------------------------------

void queue_list::move(std::vector<service::queue_row> rows, size_t gap) {
    const size_t to = index_in_gap(rows, gap);
    m_tools.segno.move_rows(std::move(rows), to, alive(), answered());
}

std::optional<size_t> queue_list::gap_beside(const std::vector<service::queue_row>& rows, bool album, bool down) const {
    const auto& lines = m_rows.lines();
    const size_t first = rows.front().index, last = rows.back().index;
    if (down) {
        size_t next = 0;
        while (next < lines.size() && (!lines[next].is_song() || lines[next].index <= last)) ++next; // the first song after them
        if (next >= lines.size()) return {};
        if (album && lines[next].of == song_line::kind::song) {
            const auto& id = lines[next].album_id;
            while (next + 1 < lines.size() && lines[next + 1].of == song_line::kind::song && lines[next + 1].album_id == id) ++next;
        }
        return lines[next].index + 1;
    }
    size_t before = lines.size() - 1;
    while (before > 0 && (!lines[before].is_song() || lines[before].index >= first)) --before;
    if (!lines[before].is_song() || lines[before].index >= first) return {};
    if (album && lines[before].of == song_line::kind::song) {
        const auto& id = lines[before].album_id;
        while (before > 0 && lines[before - 1].of == song_line::kind::song && lines[before - 1].album_id == id) --before;
    }
    return lines[before].index;
}

bool queue_list::key(const key_press& k) {
    const bool moves = k.alt && !k.ctrl && !k.shift && (k.code == VK_UP || k.code == VK_DOWN), removes = k.plain() && k.code == VK_DELETE;
    if (m_rows.focused() < 0 || (!moves && !removes)) return song_scroll::key(k);
    auto rows = m_rows.selected(); // what is highlighted, wherever the keyboard is
    if (m_waits || rows.empty() || (removes && k.again)) return true; // a key that is held would empty the queue
    const int line = m_rows.chosen();
    const bool album = line >= 0 && m_rows.lines()[static_cast<size_t>(line)].of == song_line::kind::album && m_rows.rows_of(static_cast<size_t>(line)) == rows;
    if (removes) {
        const auto before = songs_in(m_tools.segno.live());
        auto after = before;
        for (const auto& row : rows | std::views::reverse)
            if (row.index < after.size()) after.erase(after.begin() + static_cast<ptrdiff_t>(row.index));
        m_removed = {before, std::move(after), album};
        m_tools.segno.remove_rows(std::move(rows), alive(), answered());
        return true;
    }
    if (const auto gap = gap_beside(rows, album, k.code == VK_DOWN)) move(std::move(rows), *gap);
    return true;
}

} // namespace segno
