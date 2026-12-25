#include "ui/artist_view.h"

#include "draw/cover.h"
#include "look/measures.h"
#include "ui/album_view.h"
#include "ui/facts.h"
#include "ui/menus.h"
#include "ui/playing.h"

namespace segno {

using namespace measure;

artist_view::artist_view(const page_tools& t, std::string id, std::wstring name)
    : m_tools(t), m_artist{.id = std::move(id), .name = std::move(name)},
      m_covers(t, {.gap = new_gap, .most = new_most, .words = true},
          {.open = [this](size_t i) { m_tools.open(std::make_unique<album_view>(m_tools, m_albums[i])); },
              .play = [this](size_t i) { play_or_go_on(m_tools.segno, m_albums[i]); },
              .menu_of = [this](size_t i) { return album_menu(m_tools, m_albums[i], false); }, .drag_of = [this](size_t i) { return dragged_album(m_albums[i]); }}),
      m_trouble(t, [this] { load(); }), m_picture(t, 0, [this] { return m_loaded ? std::optional(dragged_artist(m_artist)) : std::nullopt; }),
      m_starts(t, {.play = [this] { play_or_go_on(m_tools.segno, m_artist); }, .shuffle = [this] { m_tools.segno.play_artist(m_artist.id, service::artist_order::discography, true); },
          .ways = [this](const rect& r) { m_tools.show_menu(artist_ways(m_tools, m_artist), below(r)); }, .more = {}}) {
    load();
}

// The artist's picture has no colour of its own at Segno: the first album's stands for it.
page_colour artist_view::colour() const {
    if (!m_loaded && !m_failed) return {.kind = page_colour::loading};
    if (m_albums.empty()) return {};
    return {page_colour::own, m_albums.front().cover, m_albums.front().accent};
}

void artist_view::load() {
    m_failed = false;
    m_tools.segno.artist(m_artist.id, alive(), m_tools.answers<artist_page>(alive(), [this](answer<artist_page> a) {
        if (a.value) {
            m_artist = std::move(a.value->artist);
            m_albums = std::move(a.value->albums);
            m_loaded = true;
            auto all = tiles_of(m_albums, true);
            for (size_t i = 0; i < all.size(); ++i) all[i].line = year_of(m_albums[i]) ? std::to_wstring(year_of(m_albums[i])) : L"";
            m_covers.show(std::move(all));
        } else if (a.gone || !m_loaded) {
            m_failed = true;
            m_trouble.failed(a.gone, L"this artist");
        }
        follow();
    }));
    follow();
}

void artist_view::follow() {
    m_starts.show(play_word(m_tools.segno.live(), m_artist), !m_albums.empty(), false);
    lay();
}

void artist_view::changed(change c) {
    if (c == change::live) follow();
    if (c == change::library || c == change::rating || (c == change::connection && m_failed)) load();
}

menu artist_view::menu_at(std::optional<point> at) {
    if (menu made = page::menu_at(at); !made.empty() || !at || !m_loaded) return made;
    return at->y + m_scroll.y() < m_picture.area().bottom ? artist_menu(m_tools, m_artist) : menu{};
}

void artist_view::place(const rect& r) {
    part::place(r);
    lay();
}

void artist_view::lay() {
    const rect& r = area();
    if (width(r) <= 0) return;
    const float left = r.left + margin, right = r.right - margin, top = r.top + page_top;
    m_picture.place(at(left, top, artist_picture, artist_picture));
    const float x = m_picture.area().right + new_gap;
    m_starts.lay(x, m_picture.area().bottom - button, right - x);
    const float y = m_picture.area().bottom + shelf_gap;
    float high = 0;
    if (m_failed) {
        consist_of({&m_picture, &m_trouble});
        m_trouble.lay(left, y, right - left);
    } else {
        consist_of({&m_picture, &m_starts, &m_covers});
        high = m_covers.lay(left, y, right - left);
    }
    m_scroll.place({left, r.top, right, r.bottom}, y + high + margin - r.top);
}

void artist_view::draw_words(painter& p, const paints& c) {
    draw_round(p, c, m_picture.area(), m_tools.covers, m_artist.cover);
    const float left = m_picture.area().right + new_gap, right = area().right - margin;
    float y = m_picture.area().top - album_title_up;
    p.text(type::album_title, m_artist.name, {left, y, right, y + album_title_line}, c.ink);
    y += album_title_line;
    if (m_loaded) p.text(type::body, count_of(static_cast<int>(m_albums.size()), L"album"), {left, y, right, y + 20}, c.ink_secondary);
}

} // namespace segno
