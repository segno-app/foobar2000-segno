#include "ui/artists_page.h"

#include "look/measures.h"
#include "ui/artist_view.h"
#include "ui/facts.h"
#include "ui/menus.h"

namespace segno {

using namespace measure;

artists_page::artists_page(const page_tools& t)
    : m_tools(t),
      m_covers(t, {.gap = artists_gap, .most = artists_most, .words = true, .name = L"Artists"},
          {.open = [this](size_t i) { m_tools.open(std::make_unique<artist_view>(m_tools, m_artists[i].id, m_artists[i].name)); },
              .menu_of = [this](size_t i) { return artist_menu(m_tools, m_artists[i]); }, .drag_of = [this](size_t i) { return dragged_artist(m_artists[i]); }}),
      m_trouble(t, [this] { load(); }) {
    load();
}

void artists_page::load() {
    m_failed = false;
    m_tools.segno.artists(alive(), m_tools.answers<std::vector<artist>>(alive(), [this](answer<std::vector<artist>> a) {
        if (a.value) {
            m_artists = std::move(*a.value);
            m_loaded = true;
        } else if (!m_loaded) {
            m_failed = true;
            m_trouble.failed(false, L"your artists");
        }
        std::vector<tile> all;
        std::vector<heading> letters;
        for (const artist& one : m_artists) {
            if (letters.empty() || letters.back().text != one.letter) letters.push_back({all.size(), one.letter});
            all.push_back({.cover = one.cover, .name = one.name, .line = count_of(one.album_count, L"album"), .other_id = one.id, .round = true});
        }
        m_covers.show(std::move(all), std::move(letters));
        if (m_loaded && m_artists.empty()) m_trouble.say(L"No artists yet.");
        if (m_artists.empty()) consist_of({&m_trouble});
        else consist_of({&m_covers});
        lay();
    }));
}

void artists_page::changed(change c) {
    if (c == change::library || (c == change::connection && m_failed)) load();
}

void artists_page::place(const rect& r) {
    part::place(r);
    lay();
}

void artists_page::lay() {
    const rect& r = area();
    if (width(r) <= 0) return;
    const float left = r.left + margin, right = r.right - margin, y = r.top + page_top;
    m_trouble.lay(left, y, right - left);
    m_scroll.place({left, r.top, right, r.bottom}, y + m_covers.lay(left, y, right - left) + margin - r.top);
}

} // namespace segno
