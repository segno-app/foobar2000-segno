#include "ui/playlist_view.h"

#include "look/measures.h"
#include "ui/facts.h"
#include "ui/menus.h"
#include "ui/playing.h"
#include "ui/tiles.h"

#include <cmath>
#include <set>

namespace segno {

using namespace measure;

playlist_view::playlist_view(const page_tools& t, playlist known)
    : m_tools(t), m_playlist(std::move(known)), m_cover_place(t, 0, [this] { return dragged_playlist(m_playlist); }),
      m_starts(t, {.play = [this] { play_or_go_on(m_tools.segno, m_playlist); }, .shuffle = [this] { shuffle(m_tools.segno, service::playlist_id{m_playlist.id}, m_playlist.song_count); },
          .ways = [this](const rect& r) { m_tools.show_menu(playlist_ways(m_tools, m_playlist), below(r)); },
          .more = [this](const rect& r) { m_tools.show_menu(playlist_menu(m_tools, m_playlist), below(r)); }}),
      m_list(t, {.row = queue_single, .title = type::body, .title_now = type::body, .fine = type::minor, .number = 0, .length = 44, .cover = result_song_cover},
          {.play = [this](const song_line& l) { m_tools.segno.play(service::playlist_id{m_playlist.id}, l.index); }, .menu_of = [this](size_t line) { return menu_of(line); },
              .drag_of = [this](size_t line) { return dragged_songs(m_list.songs_from(m_songs, line)); }}),
      m_trouble(t, [this] { load(); }) {
    load();
}

page_colour playlist_view::colour() const {
    if (!m_playlist.accent && !m_loaded && !m_failed) return {.kind = page_colour::loading};
    return {page_colour::own, m_playlist.cover, m_playlist.accent};
}

void playlist_view::load() {
    m_failed = false;
    m_tools.segno.read_playlist(m_playlist.id, alive(), m_tools.answers<playlist_page>(alive(), [this](answer<playlist_page> a) {
        if (a.value) {
            m_playlist = std::move(a.value->playlist);
            m_songs = std::move(a.value->songs);
            m_loaded = true;
        } else if (a.gone || !m_loaded) {
            m_failed = true;
            m_trouble.failed(a.gone, L"this playlist");
        }
        show();
    }));
    show();
}

void playlist_view::changed(change c) {
    if (c == change::live) follow();
    if (c == change::library || (c == change::connection && m_failed)) load();
}

void playlist_view::show() {
    std::vector<song_line> lines;
    std::set<std::string> albums;
    for (const song& s : m_songs) {
        lines.push_back({.of = song_line::kind::single, .title = s.title, .line = joined({s.artist_name, s.album_name}), .length = song_length(s.duration), .cover = s.cover, .song_id = s.id, .index = lines.size()});
        if (!s.album_id.empty()) albums.insert(s.album_id);
    }
    m_list.show(std::move(lines));
    m_facts = joined({count_of(m_playlist.song_count, L"song"), m_playlist.song_count ? long_length(m_playlist.duration) : L"",
        albums.empty() ? L"" : L"from " + count_of(static_cast<int>(albums.size()), L"album")});
    if (m_failed) consist_of({&m_cover_place, &m_trouble});
    else consist_of({&m_cover_place, &m_starts, &m_list});
    follow();
}

void playlist_view::follow() {
    const auto& l = m_tools.segno.live();
    std::optional<size_t> now;
    if (is_playing_playlist(l, m_playlist.id)) {
        // The same song can be in it twice: then it is the one that stands where the queue is.
        for (size_t i = 0; i < m_songs.size(); ++i)
            if (m_songs[i].id == l.now->song_id && (!now || static_cast<int>(i) == l.current)) now = i;
    }
    m_list.playing(now, playing_sign(l));
    m_starts.show(play_word(l, m_playlist), m_playlist.song_count > 0, !m_playlist.read_only);
    lay();
}

menu playlist_view::menu_of(size_t line) const {
    return song_menu(m_tools, m_list.songs_from(m_songs, line), [&s = m_tools.segno, id = m_playlist.id, index = m_list.lines()[line].index] { s.play(service::playlist_id{id}, index); }, true);
}

menu playlist_view::menu_at(std::optional<point> at) {
    if (menu made = page::menu_at(at); !made.empty() || m_failed) return made;
    const bool on_playlist = !at || inside(m_cover_place.area(), {at->x, at->y + m_scroll.y()}) || (at->y + m_scroll.y() < m_list.area().top && at->x > m_title.left);
    return on_playlist ? playlist_menu(m_tools, m_playlist) : menu{};
}

// ---- Places and drawing -----------------------------------------------------------------------------------------------

void playlist_view::place(const rect& r) {
    part::place(r);
    lay();
}

void playlist_view::lay() {
    const rect& r = area();
    if (width(r) <= 0) return;
    const float wide = width(r) - 2 * margin, side = std::min(page_cover_most, std::floor(wide * page_cover_share));
    const float left = r.left + margin, top = r.top + page_top, x = left + side + page_gap, right = r.right - margin;
    m_cover_place.place(at(left, top, side, side));
    float y = top + page_caption_line - 2;
    m_title = {x, y, right, y + album_title_line};
    y = m_title.bottom + 20 + page_buttons_gap;
    if (m_failed) m_trouble.lay(x, y, right - x);
    m_starts.lay(x, y, right - x);
    y += button + page_songs_gap;
    y += m_list.lay(x, y, right - x);
    m_comment = m_tools.paint.lines(type::body, m_playlist.comment, side);
    const float below_cover = top + side + details_gap + static_cast<float>(m_comment.size()) * comment_line;
    m_scroll.place({left, r.top, right, r.bottom}, std::max(y, below_cover) + margin - r.top);
}

void playlist_view::draw_words(painter& p, const paints& c) {
    const rect& picture = m_cover_place.area();
    if (m_playlist.cover.id.empty() && m_playlist.mosaic.size() >= 4) draw_mosaic(p, c, picture, m_tools.covers, m_playlist.mosaic);
    else m_cover.draw(p, c, picture, m_tools.covers, m_playlist.cover);
    float y = picture.bottom + details_gap;
    for (const auto& words : m_comment) p.text(type::body, words, {picture.left, y, picture.right, y + comment_line}, c.ink_secondary), y += comment_line;
    p.text(type::minor, L"Playlist", {m_title.left, m_title.top - page_caption_line, m_title.right, m_title.top}, c.ink_secondary);
    p.text(type::album_title, m_playlist.name, m_title, c.ink);
    p.text(type::body, m_facts, {m_title.left, m_title.bottom, m_title.right, m_title.bottom + 20}, c.ink_secondary);
    if (m_loaded && !m_failed && m_songs.empty()) p.text(type::body, L"This playlist has no songs yet.", {m_title.left, m_list.area().top, m_title.right, m_list.area().top + 20}, c.ink_secondary);
}

} // namespace segno
