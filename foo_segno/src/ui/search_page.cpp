#include "ui/search_page.h"

#include "look/measures.h"
#include "ui/album_view.h"
#include "ui/artist_view.h"
#include "ui/facts.h"
#include "ui/menus.h"
#include "ui/playing.h"

#include <cmath>
#include <cwctype>
#include <ranges>

namespace segno {

using namespace measure;

namespace {

constexpr const wchar_t* kinds[] = {L"All", L"Artists", L"Albums", L"Songs"}; // the last three as in result_kind
constexpr const wchar_t* show_all = L"Show all";
constexpr size_t tile_rows = 2, first_songs = 20; // of each kind while all are shown
constexpr int more = 100;

// Within a sentence.
std::wstring lower(std::wstring kind) {
    kind.front() = static_cast<wchar_t>(std::towlower(kind.front()));
    return kind;
}

// Equal matches come by their plays, so a play between two answers can bring one again.
template <class T>
void add_new(std::vector<T>& all, std::vector<T> next) {
    for (auto& one : next)
        if (std::ranges::find(all, one.id, &T::id) == all.end()) all.push_back(std::move(one));
}

} // namespace

search_page::search_page(const page_tools& t, std::wstring words)
    : m_tools(t), m_words(std::move(words)), m_tabs(t.paint, {std::begin(kinds), std::end(kinds)}, [this](int tab) { choose(tab); }),
      m_headings{kind_heading{*this, 1}, kind_heading{*this, 2}, kind_heading{*this, 3}},
      m_artists(t, kinds[1], {.open = [this](size_t i) { m_tools.open(std::make_unique<artist_view>(m_tools, m_found.artists[i].id, m_found.artists[i].name, m_found.artists[i].cover)); },
                             .menu_of = [this](size_t i) { return artist_menu(m_tools, m_found.artists[i]); }, .drag_of = [this](size_t i) { return dragged_artist(m_found.artists[i]); }}),
      m_albums(t, kinds[2], {.open = [this](size_t i) { m_tools.open(std::make_unique<album_view>(m_tools, m_found.albums[i])); }, .play = [this](size_t i) { play_or_go_on(m_tools.segno, m_found.albums[i]); },
                             .menu_of = [this](size_t i) { return album_menu(m_tools, m_found.albums[i]); }, .drag_of = [this](size_t i) { return dragged_album(m_found.albums[i]); }}),
      m_songs(t, {.row = queue_single, .title = type::body, .title_now = type::body, .fine = type::minor, .number = 0, .length = 44, .cover = result_song_cover},
          {.play = [this](const song_line& l) { m_tools.segno.play(service::song_ids{{l.song_id}}); },
              .menu_of = [this](size_t line) {
                  return song_menu(m_tools, m_songs.songs_from(m_found.songs, line), [&s = m_tools.segno, id = m_songs.lines()[line].song_id] { s.play(service::song_ids{{id}}); }, true);
              },
              .drag_of = [this](size_t line) { return dragged_songs(m_songs.songs_from(m_found.songs, line)); }}),
      m_trouble(t, [this] { load(); }) {
    load();
}

int search_page::count(const search_results& r, int tab) { return static_cast<int>(tab == 1 ? r.artists.size() : tab == 2 ? r.albums.size() : r.songs.size()); }
int search_page::total(const search_results& r, int tab) { return std::max(count(r, tab), tab == 1 ? r.artists_total : tab == 2 ? r.albums_total : r.songs_total); }

// ---- What Segno finds -------------------------------------------------------------------------------------------------

void search_page::ask(std::wstring words) {
    if (without_ends(words) == without_ends(m_words)) return;
    m_words = std::move(words);
    m_opens = false;
    load();
}

void search_page::load() {
    ++m_turn;
    m_reading = m_waits = false;
    m_tools.segno.search(without_ends(m_words), alive(), m_tools.answers<search_results>(alive(), [this, turn = m_turn, words = without_ends(m_words)](answer<search_results> a) {
        if (words != without_ends(m_words)) return;
        if (a.value) {
            // Asked again, the tab stays as long as it was, so what is in sight stays there.
            if (m_have && words == m_answered && m_tabs.marked()) {
                if (turn == m_turn) lengthen(std::move(*a.value), count(m_found, m_tabs.marked()));
            } else take(std::move(*a.value), words);
        } else if (!m_have || words != m_answered) {
            m_have = m_opens = false; // a page that opens by itself long after Enter would surprise
            m_failed = true;
            m_trouble.failed(false, L"the results");
            show();
        }
    }));
}

void search_page::lengthen(search_results r, int least) {
    const int tab = m_tabs.marked(), have = count(r, tab);
    m_reading = tab && have < least && have < total(r, tab);
    if (!m_reading) return take(std::move(r), m_answered);
    m_tools.segno.search_more(m_answered, static_cast<result_kind>(tab - 1), have, more, alive(),
        m_tools.answers<search_results>(alive(), [this, r = std::move(r), least, have, tab, turn = m_turn](answer<search_results> a) mutable {
            if (turn != m_turn) return;
            m_reading = false;
            m_waits = !a.value;
            if (m_waits) return;
            add_new(r.artists, std::move(a.value->artists));
            add_new(r.albums, std::move(a.value->albums));
            add_new(r.songs, std::move(a.value->songs));
            if (count(r, tab) > have) lengthen(std::move(r), least);
            else take(std::move(r), m_answered);
        }));
}

void search_page::take(search_results r, std::wstring words) {
    const bool others = !m_have || words != m_answered;
    m_found = std::move(r);
    m_answered = std::move(words);
    m_have = true;
    m_failed = false;
    show();
    if (others) m_scroll.jump(0);
}

void search_page::shown() {
    m_opens = false;
    load();
}

void search_page::changed(change c) {
    if (c == change::library || (c == change::connection && m_failed)) load();
    if (c == change::connection && m_tools.segno.connection() == connection::online) m_waits = false;
    if (c == change::live) show(); // which song plays
}

// Only what is in front gets time: a page that was left meanwhile opens nothing, and the end of the list does not matter.
float search_page::step(passed t) {
    const int tab = m_tabs.marked();
    if (m_opens && m_have && m_answered == without_ends(m_words)) m_tools.box->post(alive(), [this] { if (std::exchange(m_opens, false)) open_best(); });
    if (m_have && tab && !m_reading && !m_waits && m_scroll.y() > m_scroll.most() - 2 * m_scroll.page() && count(m_found, tab) < total(m_found, tab)) {
        ++m_turn;
        lengthen(m_found, count(m_found, tab) + 1);
    }
    return page::step(t);
}

// ---- What Enter opens -------------------------------------------------------------------------------------------------

std::optional<result_kind> search_page::best() const {
    const auto kind = m_tabs.marked() ? std::optional(static_cast<result_kind>(m_tabs.marked() - 1)) : m_found.best;
    if (!kind || !count(m_found, static_cast<int>(*kind) + 1)) return {};
    if (*kind == result_kind::songs && m_found.songs.front().album_id.empty()) return {}; // there is nothing to open
    return kind;
}

void search_page::open_best() {
    m_opens = !m_have || m_answered != without_ends(m_words);
    if (m_opens && m_failed) load();
    const auto kind = m_opens ? std::nullopt : best();
    if (!kind) return;
    if (*kind == result_kind::artists) m_tools.open(std::make_unique<artist_view>(m_tools, m_found.artists.front().id, m_found.artists.front().name, m_found.artists.front().cover));
    else m_tools.open(std::make_unique<album_view>(m_tools, *kind == result_kind::albums ? m_found.albums.front() : album_of(m_found.songs.front())));
}

void search_page::choose(int tab) {
    if (tab == m_tabs.marked()) return;
    ++m_turn;
    m_reading = m_waits = false;
    m_tabs.mark(tab);
    show();
    m_scroll.jump(0);
}

int search_page::first_stop() const { return std::max(0, std::min(m_tabs.stops() + (m_tabs.marked() ? 0 : m_headings[0].stops()), stops() - 1)); }

// ---- What is shown ----------------------------------------------------------------------------------------------------

void search_page::show() {
    if (m_failed) consist_of({&m_trouble});
    if (!m_have) return lay();
    const int tab = m_tabs.marked();
    if (!count(m_found, 1) && !count(m_found, 2) && !count(m_found, 3)) {
        m_trouble.say(L"No results for “" + m_answered + L"”");
        consist_of({&m_trouble});
        return lay();
    }
    m_columns = result_tiles::columns(width(area()) - 2 * margin);
    const auto kind = best();
    constexpr ptrdiff_t every = PTRDIFF_MAX;
    const ptrdiff_t tiles = tab ? every : static_cast<ptrdiff_t>(tile_rows * m_columns), songs = tab ? every : static_cast<ptrdiff_t>(first_songs);
    std::vector<result_tiles::result> artists, albums;
    if (tab < 2)
        for (const artist& a : m_found.artists | std::views::take(tiles)) artists.push_back({a.id, cover_of(m_tools.segno.live(), a), a.name, count_of(a.album_count, L"album")});
    if (!tab || tab == 2)
        for (const album& a : m_found.albums | std::views::take(tiles)) albums.push_back({a.id, cover_of(m_tools.segno.live(), a), a.name, joined({a.artist_name, year_of(a) ? std::to_wstring(year_of(a)) : L""})});
    std::vector<song_line> lines;
    std::optional<size_t> now;
    if (!tab || tab == 3)
        for (const song& s : m_found.songs | std::views::take(songs)) {
            if (m_tools.segno.live().now && m_tools.segno.live().now->song_id == s.id) now = lines.size();
            lines.push_back({.of = song_line::kind::single, .title = s.title, .line = joined({s.artist_name, s.album_name}), .length = song_length(s.duration),
                .cover = s.cover, .song_id = s.id, .index = lines.size(), .best = kind == result_kind::songs && lines.empty()});
        }
    const size_t seen[] = {artists.size(), albums.size(), lines.size()};
    m_artists.show(std::move(artists), kind == result_kind::artists);
    m_albums.show(std::move(albums), kind == result_kind::albums);
    m_songs.show(std::move(lines));
    m_songs.playing(now, playing_sign(m_tools.segno.live()));

    std::vector<part*> all{&m_tabs};
    part* const lists[] = {&m_artists, &m_albums, &m_songs};
    for (size_t i = 0; i < 3; ++i) {
        if (!seen[i]) continue;
        m_headings[i].total = total(m_found, static_cast<int>(i) + 1);
        m_headings[i].all_link = m_headings[i].total > static_cast<int>(seen[i]);
        if (!tab) all.push_back(&m_headings[i]);
        all.push_back(lists[i]);
    }
    if (all.size() == 1) { // the tab stays: other words may find some of its kind
        m_trouble.say(L"No " + lower(kinds[tab]) + L" found.");
        all.push_back(&m_trouble);
    }
    consist_of(std::move(all));
    lay();
}

void search_page::place(const rect& r) {
    part::place(r);
    if (m_have && !m_failed && result_tiles::columns(width(r) - 2 * margin) != m_columns) show();
    else lay();
}

void search_page::lay() {
    const rect& r = area();
    if (width(r) <= 0) return;
    const float left = r.left + margin, wide = width(r) - 2 * margin;
    m_tabs.lay(left, r.top + tabs_top);
    const bool all = !m_tabs.marked();
    float y = m_tabs.area().bottom + (all ? page_top : results_top);
    m_trouble.lay(left, parts().size() == 1 ? r.top + page_top : y, wide);
    for (part* one : parts()) {
        if (auto* const h = dynamic_cast<kind_heading*>(one)) {
            h->lay(left, y, wide);
            y = h->area().bottom + heading_gap;
        } else if (one == &m_songs) y += m_songs.lay(left + plate_out, y, wide - 2 * plate_out); // all covers in one line
        else if (auto* const t = dynamic_cast<result_tiles*>(one)) y += t->lay(left, y, wide) + results_apart - result_row_gap;
    }
    m_scroll.place({left, r.top, left + wide, r.bottom}, y + margin - r.top);
}

std::wstring search_page::kind_heading::name_of(int) const { return show_all + (L" " + lower(kinds[tab])); }

void search_page::kind_heading::lay(float left, float top, float wide) {
    place({left, top, left + wide + flat_button_side, top + heading_line}); // the word ends at the page's edge, and its plate stands out
    const float link = std::ceil(of.m_tools.paint.text_width(type::strong, show_all)) + 2 * flat_button_side;
    m_buttons[0].on = all_link;
    m_buttons[0].at = {area().right - link, top, area().right, area().bottom};
}

void search_page::kind_heading::draw(painter& p, const paints& c) {
    const rect& r = area();
    const std::wstring name = kinds[tab];
    p.text(type::shelf_title, name, r, c.ink);
    p.text(type::body, std::to_wstring(total), {r.left + p.text_width(type::shelf_title, name) + shelf_name_gap, r.top, r.right, r.bottom}, c.ink_secondary);
    if (!all_link) return;
    draw_plate(p, c, 0, false);
    p.text(type::strong, show_all, m_buttons[0].at, c.accent_text, side::middle);
}

} // namespace segno
