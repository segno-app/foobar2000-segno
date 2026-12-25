#include "ui/home_page.h"

#include "look/measures.h"
#include "ui/album_view.h"
#include "ui/facts.h"
#include "ui/menus.h"
#include "ui/playing.h"
#include "ui/playlist_view.h"

#include <cmath>
#include <iterator>

namespace segno {

using namespace measure;

constexpr int shelf_albums = 100; // of each shelf: some pages of them, also in a wide window

home_page::home_page(const page_tools& t)
    : m_tools(t),
      m_large(t, {.gap = 0, .most = 1e6f, .rows = 1, .name = L"Last played"}, [this] {
          auto a = albums_of(recent);
          a.pointed = [this](int index) { m_beside.name(index < 0 ? nullptr : &m_large.all().front()); };
          return a;
      }()),
      m_beside(t, L"Recently played", {.gap = home_gap, .most = home_most, .rows = 2}, albums_of(recent, 1)),
      m_added(t, L"New in library", {.gap = new_gap, .most = new_most, .words = true, .rows = 1}, albums_of(added)),
      m_best(t, L"Best new", {.gap = best_gap, .most = best_most, .rows = 2}, albums_of(best)),
      m_lists(t, L"Playlists", {.gap = new_gap, .most = new_most, .words = true},
          {.open = [this](size_t i) { m_tools.open(std::make_unique<playlist_view>(m_tools, m_playlists[i])); }, .play = [this](size_t i) { play_or_go_on(m_tools.segno, m_playlists[i]); },
              .menu_of = [this](size_t i) { return playlist_menu(m_tools, m_playlists[i]); }, .drag_of = [this](size_t i) { return dragged_playlist(m_playlists[i]); }}),
      m_trouble(t, [this] { load(); }) {
    load();
}

tiles::actions home_page::albums_of(int which, size_t skip) {
    const auto of = [this, which, skip](size_t i) -> const album& { return (which == recent ? m_recent : m_got[static_cast<size_t>(which)].albums)[i + skip]; };
    return {.open = [this, of](size_t i) { m_tools.open(std::make_unique<album_view>(m_tools, of(i))); },
        .play = [this, of](size_t i) { play_or_go_on(m_tools.segno, of(i)); }, .menu_of = [this, of](size_t i) { return album_menu(m_tools, of(i)); }, .drag_of = [of](size_t i) { return dragged_album(of(i)); }};
}

void home_page::load() {
    constexpr album_order orders[] = {album_order::played, album_order::added, album_order::best_new};
    for (int i = recent; i <= best; ++i)
        m_tools.segno.shelf(orders[i], shelf_albums, alive(), m_tools.answers<album_list>(alive(), [this, i](answer<album_list> a) {
            answered& got = m_got[static_cast<size_t>(i)];
            got.here |= a.value.has_value();
            got.failed = !a.value;
            if (a.value) got.albums = std::move(a.value->albums);
            show();
        }));
    m_tools.segno.playlists(alive(), m_tools.answers<std::vector<playlist>>(alive(), [this](answer<std::vector<playlist>> a) {
        answered& got = m_got[playlist_shelf];
        got.here |= a.value.has_value();
        got.failed = !a.value;
        if (a.value) m_playlists = std::move(*a.value);
        show();
    }));
}

void home_page::changed(change c) {
    if (c == change::library || c == change::rating) load();
    if (c == change::connection && std::ranges::any_of(m_got, &answered::failed)) load();
    if (c == change::live && m_tools.segno.live().now && m_tools.segno.live().now->album_id != m_playing) show();
}

void home_page::show() {
    // All of them at once, so that none pushes another one down. The playlists are the last and may come later.
    if (!std::ranges::all_of(m_got.begin(), m_got.begin() + playlist_shelf, [](const auto& g) { return g.here || g.failed; })) return;
    const auto& now = m_tools.segno.live().now;
    m_playing = now ? now->album_id : "";
    m_recent.clear();
    std::ranges::copy_if(m_got[recent].albums, std::back_inserter(m_recent), [&](const album& a) { return a.id != m_playing; });
    const std::span<const album> all = m_recent;
    m_large.show(tiles_of(all.first(std::min<size_t>(1, all.size())), true));
    m_beside.covers().show(tiles_of(all.subspan(std::min<size_t>(1, all.size())), true));
    m_added.covers().show(tiles_of(m_got[added].albums, true));
    m_best.covers().show(tiles_of(m_got[best].albums, false)); // they are there for their rating
    std::vector<tile> lists;
    for (const playlist& l : m_playlists)
        lists.push_back({.cover = l.cover, .mosaic = l.cover.id.empty() ? l.mosaic : std::vector<cover_id>{}, .name = l.name,
            .line = joined({count_of(l.song_count, L"song"), l.song_count ? long_length(l.duration) : L""}), .other_id = l.id});
    m_lists.covers().show(std::move(lists));

    const bool nothing = m_recent.empty() && m_got[added].albums.empty() && m_got[best].albums.empty() && m_playlists.empty();
    if (nothing && std::ranges::any_of(m_got, &answered::failed)) m_trouble.failed(false, L"your music");
    else m_trouble.say(L"No albums yet. Music that Segno finds in its folders appears here.");
    if (nothing) consist_of({&m_trouble});
    else consist_of({&m_large, &m_beside, &m_added, &m_best, &m_lists});
    lay();
}

void home_page::place(const rect& r) {
    part::place(r);
    lay();
}

void home_page::lay() {
    const rect& r = area();
    if (width(r) <= 0) return;
    const float left = r.left + margin, wide = width(r) - 2 * margin;
    float y = r.top + page_top;
    m_trouble.lay(left, y, wide);
    if (!m_recent.empty()) {
        // The large cover ends level with the two rows beside it, whose covers are as large as the room that it leaves lets them be:
        // its side and theirs are found together.
        float large = 0;
        for (int i = 0; i < 30; ++i) {
            const float beside = wide - large - home_large_gap, n = std::max(1.f, std::ceil((beside + home_gap) / (home_most + home_gap)));
            large = heading_line + heading_gap + 2 * (beside - home_gap * (n - 1)) / n + home_gap;
        }
        m_large.lay(left, y, large);
        m_beside.lay(left + large + home_large_gap, y, wide - large - home_large_gap);
        y += large + shelf_gap;
    }
    for (shelf* s : {&m_added, &m_best, &m_lists})
        if (const float high = s->lay(left, y, wide); high > 0) y += high + shelf_gap;
    m_scroll.place({left, r.top, left + wide, r.bottom}, y - shelf_gap + margin - r.top);
}

} // namespace segno
