#include "ui/artists_page.h"

#include "look/measures.h"
#include "ui/artist_view.h"
#include "ui/facts.h"
#include "ui/menus.h"

#include <cmath>

namespace segno {

using namespace measure;

constexpr int recent_most = 24; // some pages of the shelf
constexpr const wchar_t* all_artists = L"All artists";

static tile tile_of(const artist& a) {
    return {.cover = a.cover, .name = a.name, .line = count_of(a.album_count, L"album"), .other_id = a.id, .round = true};
}

artists_page::artists_page(const page_tools& t)
    : m_tools(t),
      m_recent(t, L"Recently played", {.of = tiles::look::kind::circles, .gap = artist_apart, .most = artist_circle, .words = 1, .rows = 1}, actions_of(m_played.artists)),
      m_covers(t, {.of = tiles::look::kind::list, .name = all_artists}, actions_of(m_named.artists)),
      m_trouble(t, [this] { load(); }) {
    load();
}

tiles::actions artists_page::actions_of(const std::vector<artist>& these) {
    return {.open = [this, &these](size_t i) { m_tools.open(std::make_unique<artist_view>(m_tools, these[i].id, these[i].name, these[i].cover)); },
        .menu_of = [this, &these](size_t i) { return artist_menu(m_tools, these[i]); }, .drag_of = [&these](size_t i) { return dragged_artist(these[i]); }};
}

void artists_page::load() {
    const auto into = [this](answered& got) {
        return m_tools.answers<std::vector<artist>>(alive(), [this, &got](answer<std::vector<artist>> a) {
            if (a.value) got = {.artists = std::move(*a.value), .here = true, .whole = !a.beginning};
            else if (got.whole) got.failed = true;
            else got = {.failed = true}; // the beginning alone would look like all of them
            show();
        });
    };
    m_tools.segno.recent_artists(recent_most, alive(), into(m_played));
    m_tools.segno.artists(alive(), into(m_named));
}

void artists_page::show() {
    // Both at once, so that the shelf pushes nothing down.
    if (!(m_played.here || m_played.failed) || !(m_named.here || m_named.failed)) return;
    std::vector<tile> played, named;
    std::vector<heading> letters;
    for (const artist& one : m_played.artists) played.push_back(tile_of(one));
    for (const artist& one : m_named.artists) {
        if (letters.empty() || letters.back().text != one.letter) letters.push_back({named.size(), one.letter});
        named.push_back(tile_of(one));
    }
    m_recent.covers().show(std::move(played));
    m_covers.show(std::move(named), std::move(letters));
    if (!m_named.here) m_trouble.failed(false, L"your artists");
    else if (m_named.whole) m_trouble.say(L"No artists yet.");
    if (m_named.artists.empty()) consist_of({&m_trouble});
    else consist_of({&m_recent, &m_covers});
    lay();
}

void artists_page::changed(change c) {
    if (c == change::library || (c == change::connection && (m_played.failed || m_named.failed))) load();
}

void artists_page::place(const rect& r) {
    part::place(r);
    lay();
}

void artists_page::lay() {
    const rect& r = area();
    if (width(r) <= 0) return;
    const float left = r.left + margin, wide = width(r) - 2 * margin;
    float y = r.top + page_top;
    m_trouble.lay(left, y, wide);
    if (const float high = m_recent.lay(left, y, wide); high > 0) y += high + shelf_gap;
    m_head = {left, y, left + wide, y + artists_head};
    y = m_head.bottom + letter_above;
    m_scroll.place({left, r.top, left + wide, r.bottom}, y + m_covers.lay(left, y, wide) + margin - r.top);
}

void artists_page::draw_words(painter& p, const paints& c) {
    if (m_named.artists.empty()) return;
    p.text(type::shelf_title, all_artists, m_head, c.ink);
    if (!m_named.whole) return; // how many there are is not known yet
    const float wide = std::ceil(p.text_width(type::shelf_title, all_artists));
    p.text(type::body, number_of(static_cast<int>(m_named.artists.size())), {m_head.left + wide + release_count_gap, m_head.top, m_head.right, m_head.bottom}, c.ink_secondary);
}

} // namespace segno
