#include "ui/album_view.h"

#include "look/measures.h"
#include "ui/artist_view.h"
#include "ui/facts.h"
#include "ui/menus.h"
#include "ui/playing.h"

#include <cmath>

namespace segno {

using namespace measure;

// That it stopped is said only while Play offers to go on there.
static bool is_left(const album& a, const live& l) { return left_in(a) && !is_playing_album(l, a.id); }

static std::vector<details::fact> facts_of(const album& a, const live& l) {
    return {is_left(a, l) ? stopped_fact(*a.resume, l, std::time(nullptr)) : details::fact{L"Stopped"}, {L"Genres", genres_in_line(a.genres)}, {L"Edition", a.year != year_of(a) && a.year ? std::to_wstring(a.year) : L""},
        {L"Added", a.created ? month(a.created) : L""}, {L"Label", a.label}, {L"Catalogue", a.catalogue}, {L"Format", a.format}, {L"Plays", plays_line(a.play_count, a.last_heard)}};
}

// ---- The page ---------------------------------------------------------------------------------------------------------

album_view::album_view(const page_tools& t, album known)
    : m_tools(t), m_album(std::move(known)), m_cover_place(t, 0, [this] { return dragged_album(m_album); }),
      m_artists(t, type::title, [&t](const credit_part& to) { t.open(std::make_unique<artist_view>(t, to.artist_id, to.text)); }),
      m_starts(t, {.play = [this] { play_or_go_on(m_tools.segno, m_album); }, .shuffle = [this] { shuffle(m_tools.segno, service::album_id{m_album.id}, m_album.song_count); },
          .ways = [this](const rect& r) { m_tools.show_menu(album_ways(m_tools, m_album), on_panel(r)); }, .more = {}}), m_stars(t),
      m_list(t, {song_row, type::body, type::body, type::minor, 36, 60}, {.play = [this](const song_line& l) { m_tools.segno.play(service::album_id{m_album.id}, l.index); }, .menu_of = [this](size_t line) { return menu_of(line); },
          .drag_of = [this](size_t line) { return dragged_songs(m_list.songs_from(m_songs, line)); }}),
      m_details(t), m_trouble(t, [this] { load(); }) {
    m_details.folded = [this] { lay(); };
    show_album();
    load();
}

cover_id album_view::coloured_by() const { return m_album.cover; }

void album_view::load() {
    m_failed = false;
    m_tools.segno.album(m_album.id, alive(), m_tools.answers<album_page>(alive(), [this](answer<album_page> a) {
        if (a.value) {
            m_album = std::move(a.value->album);
            m_songs = std::move(a.value->songs);
            m_loaded = true;
            show_songs();
        } else if (a.gone || !m_loaded) {
            m_failed = true;
            m_trouble.failed(a.gone, L"this album");
        }
        show_album();
    }));
    show_album();
}

void album_view::changed(change c) {
    if (c == change::live) follow();
    if (c == change::library || (c == change::connection && m_failed)) load();
    if (c == change::rating && m_tools.segno.rated().id == m_album.id) {
        m_album.rating = m_tools.segno.rated().rating;
        m_stars.show(m_album.id, m_album.rating);
    }
}

void album_view::show_album() {
    m_artists.show(m_album.by.empty() ? credit{{m_album.artist_name, {}}} : m_album.by);
    m_stars.show(m_loaded ? m_album.id : std::string(), m_album.rating);
    if (m_failed) consist_of({&m_cover_place, &m_artists, &m_trouble});
    else consist_of({&m_cover_place, &m_artists, &m_starts, &m_stars, &m_list, &m_details});
    follow();
}

void album_view::show_songs() {
    std::vector<song_line> lines;
    int disc = 0;
    for (size_t i = 0; i < m_songs.size(); ++i) {
        const song& s = m_songs[i];
        if (m_album.discs.size() > 1 && s.disc != disc) {
            disc = s.disc;
            const auto of = std::ranges::find(m_album.discs, disc, &album::disc::number);
            lines.push_back({.of = song_line::kind::disc, .title = joined({L"Disc " + std::to_wstring(disc), of == m_album.discs.end() ? L"" : of->title})});
        }
        lines.push_back({.number = s.track ? std::to_wstring(s.track) : L"–", .title = s.title, .length = song_length(s.duration), .song_id = s.id, .index = i});
    }
    m_list.show(std::move(lines));
}

void album_view::follow() {
    const auto& l = m_tools.segno.live();
    std::optional<size_t> now;
    if (is_playing_album(l, m_album.id))
        for (size_t i = 0; i < m_songs.size(); ++i)
            if (m_songs[i].id == l.now->song_id) now = i;
    m_list.playing(now, playing_sign(l));
    m_starts.show(play_word(l, m_album.id, left_in(m_album)), true, false, left_in(m_album));
    if (m_loaded) {
        m_facts_at = std::time(nullptr);
        m_minute = 60;
        m_details.show(facts_of(m_album, l), m_album.genres);
    }
    lay();
}

float album_view::step(passed t) {
    const float next = page::step(t);
    if (!m_loaded || !is_left(m_album, m_tools.segno.live())) return next;
    const std::time_t now = std::time(nullptr);
    if ((m_minute -= t.seconds) <= 0 || (m_facts_at && now - m_facts_at >= 60)) follow(); // "5 minutes ago" does not stay true
    return std::min(next, m_minute);
}

menu album_view::menu_of(size_t line) const {
    return song_menu(m_tools, m_list.songs_from(m_songs, line), [&s = m_tools.segno, id = m_album.id, index = m_list.lines()[line].index] { s.play(service::album_id{id}, index); }, false);
}

menu album_view::menu_at(std::optional<point> at) {
    if (menu made = page::menu_at(at); !made.empty() || m_failed) return made;
    const bool on_album = !at || inside(m_cover_place.area(), {at->x, at->y + m_scroll.y()}) || (at->y + m_scroll.y() < m_list.area().top && at->x > m_title.left);
    return on_album ? album_menu(m_tools, m_album, true, m_songs) : menu{};
}

// ---- Places and drawing -----------------------------------------------------------------------------------------------

void album_view::place(const rect& r) {
    part::place(r);
    lay();
}

void album_view::lay() {
    const rect& r = area();
    if (width(r) <= 0) return;
    const float wide = width(r) - 2 * margin, side = page_cover(wide);
    const float left = r.left + margin, top = r.top + page_top, x = left + side + page_gap, right = r.right - margin;
    m_cover_place.place(at(left, top, side, side));
    float y = top - album_title_up;
    m_title = {x, y, right, y + album_title_line};
    m_artists.lay(x, y += album_title_line, right - x, page_artist_line);
    m_line = at(x, y += page_artist_line + page_facts_gap, right - x, 20);
    y += 20;
    // Beside the buttons while all of these fit, and else on a line of their own (design guide §12).
    const float for_stars = flat_button_gap + stars::wide();
    const bool beside = m_starts.widest() + for_stars <= right - x;
    if (!beside) m_stars.place(at(x, y += page_facts_gap, stars::wide(), page_stars_line)), y += page_stars_line;
    y += page_buttons_gap;
    if (m_failed) m_trouble.lay(x, y, right - x);
    if (beside) m_stars.place(at(right - stars::wide(), y, stars::wide(), button));
    m_starts.lay(x, y, right - x - (beside ? for_stars : 0));
    y += button + page_songs_gap;
    y += m_list.lay(x, y, right - x);
    const float below = top + side + details_gap;
    const float foot = std::max(y, below + m_details.lay(left, below, side));
    m_scroll.place({left, r.top, right, r.bottom}, foot + margin - r.top);
}

void album_view::draw_words(painter& p, const paints& c) {
    const rect& cover = m_cover_place.area();
    m_cover_place.leaned(p, [&] {
        if (!m_tools.covers.left_out(cover, {m_album.cover})) p.shadow(cover, cover_corner(width(cover)), shade_down, shade_soft, c.shade, shade_top * shade_soft);
        m_cover.draw(p, c, cover, m_tools.covers, {m_album.cover});
    });
    p.text(type::album_title, m_album.name, m_title, c.ink);
    p.text(type::body, album_line(m_album), m_line, c.ink_secondary);
}

} // namespace segno
