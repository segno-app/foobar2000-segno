#include "ui/artist_view.h"

#include "look/measures.h"
#include "ui/album_view.h"
#include "ui/facts.h"
#include "ui/menus.h"
#include "ui/playing.h"

#include <cwchar>

namespace segno {

using namespace measure;

artist_view::artist_view(const page_tools& t, std::string id, std::wstring name, cover_id cover)
    : m_tools(t), m_artist{.id = std::move(id), .name = std::move(name), .cover = std::move(cover)}, m_picture(t, 0, [this] { return m_loaded ? std::optional(dragged_artist(m_artist)) : std::nullopt; }),
      m_starts(t, {.play = [this] { play_or_go_on(m_tools.segno, m_artist); }, .shuffle = [this] { m_tools.segno.play_artist(m_artist.id, service::artist_order::discography, true); },
          .ways = [this](const rect& r) { m_tools.show_menu(artist_ways(m_tools, m_artist), on_panel(r)); }, .more = {}}),
      m_releases(t, {.open = [this](const album& a) { m_tools.open(std::make_unique<album_view>(m_tools, a)); },
          .play = [this](const album& a) { play_or_go_on(m_tools.segno, a); }, .menu_of = [this](const album& a) { return album_menu(m_tools, a, a.by.empty() || a.by.front().artist_id != m_artist.id); }}),
      m_details(t), m_trouble(t, [this] { load(); }) {
    m_details.folded = [this] { lay(); };
    load();
}

static std::vector<details::fact> facts_of(const artist& a) {
    constexpr wchar_t star_sign = 0xE735;
    wchar_t mean[8] = L"";
    if (a.mean_rating > 0) std::swprintf(mean, std::size(mean), L"%.1f", a.mean_rating);
    return {{L"Genres", genres_in_line(a.genres)}, {L"Songs", a.song_count ? number_of(a.song_count) : L""}, {L"Plays", plays_line(a.play_count, a.last_played)},
        {L"Rating", mean, star_sign}};
}

void artist_view::load() {
    m_failed = false;
    m_tools.segno.artist(m_artist.id, alive(), m_tools.answers<artist_page>(alive(), [this](answer<artist_page> a) {
        if (a.value) {
            m_artist = std::move(a.value->artist);
            m_any = !a.value->albums.empty();
            m_loaded = true;
            m_releases.show(std::move(a.value->albums), std::move(a.value->sections));
            m_details.show(facts_of(m_artist), m_artist.genres);
        } else if (a.gone || !m_loaded) {
            m_failed = true;
            m_trouble.failed(a.gone, L"this artist");
        }
        follow();
    }));
    follow();
}

void artist_view::follow() {
    m_starts.show(play_word(m_tools.segno.live(), m_artist), m_any, false);
    if (m_failed) consist_of({&m_picture, &m_trouble});
    else consist_of({&m_picture, &m_starts, &m_releases, &m_details});
    lay();
}

void artist_view::changed(change c) {
    if (c == change::live) follow();
    if (c == change::library || c == change::rating || (c == change::connection && m_failed)) load();
}

void artist_view::wheel(float notches) { m_releases.wheel(notches); }
bool artist_view::key(const key_press& k) { return page::key(k) || (!m_failed && m_releases.key(k)); }

menu artist_view::menu_at(std::optional<point> at) {
    if (menu made = page::menu_at(at); !made.empty() || !at || !m_loaded) return made;
    return inside(m_picture.area(), *at) || inside(m_name, *at) ? artist_menu(m_tools, m_artist) : menu{};
}

void artist_view::place(const rect& r) {
    part::place(r);
    lay();
}

// The picture leaves room for its facts below it, so that the page has nothing to scroll but the albums.
void artist_view::lay() {
    const rect& r = area();
    if (width(r) <= 0) return;
    const float wide = width(r) - 2 * margin, left = r.left + margin, right = r.right - margin, top = r.top + page_top;
    const float side = std::max(page_cover_least, std::min(page_cover(wide), height(r) - artist_facts));
    m_picture.place(at(left, top, side, side));
    m_details.lay(left, top + side + details_gap, side);
    const float x = left + side + (width(r) < artist_narrow ? artist_gap_narrow : page_gap);
    m_name = {x, top, right, top + artist_name};
    m_starts.lay(x, m_name.bottom, right - x);
    const rect below{x - plate_out, m_name.bottom + button, right + plate_out, r.bottom};
    if (m_failed) m_trouble.lay(x, below.top + release_first, right - x);
    m_releases.place(m_failed ? rect{} : below);
    m_scroll.place({left, r.top, right, r.bottom}, height(r));
}

void artist_view::draw_words(painter& p, const paints& c) {
    const rect& picture = m_picture.area();
    const cover_face face = own_face_of(m_artist, m_loaded);
    m_picture.leaned(p, [&] {
        if (!m_tools.covers.left_out(picture, face)) p.shadow(picture, cover_corner(width(picture)), shade_down, shade_soft, c.shade, shade_top * shade_soft);
        draw_picture(p, c, picture, m_tools.covers, face);
    });
    m_title.fit(p, m_artist.name, width(m_name), {artist_title, artist_title_least});
    m_title.draw(p, {m_name.left, m_name.top - m_title.rise()}, c.ink);
}

} // namespace segno
