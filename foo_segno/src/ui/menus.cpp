#include "ui/menus.h"

#include "ui/album_view.h"
#include "ui/artist_view.h"
#include "ui/facts.h"
#include "ui/playing.h"
#include "ui/queue_lines.h"

namespace segno {
namespace {

menu_item show_album(const page_tools& t, album known) {
    return {L"Show album", [&t, known = std::move(known)] { t.open(std::make_unique<album_view>(t, known)); }};
}
menu_item show_artist(const page_tools& t, std::string id, std::wstring name) {
    return {L"Show artist", [&t, id = std::move(id), name = std::move(name)] { t.open(std::make_unique<artist_view>(t, id, name)); }};
}

// What is in the live queue pauses or goes on, whatever plays by the time it is chosen; what was begun can also start again.
void add_play(menu& m, service& s, std::wstring word, bool in_queue, std::function<void()> play, std::function<void()> from_start) {
    const bool first = word == L"Play";
    const auto button = s.live().state == live::state::playing ? service::button::pause : service::button::play;
    m.push_back({std::move(word), in_queue ? std::function<void()>([&s, button] { s.press(button); }) : std::move(play)});
    if (!first) m.push_back({L"Play from start", std::move(from_start)});
}

void add_queue(menu& m, service& s, const service::music& of, const std::wstring& next = L"Play next", const std::wstring& append = L"Add to queue") {
    m.push_back({next, [&s, of] { s.play_next(of); }});
    m.push_back({append, [&s, of] { s.append(of); }});
}

menu_item rating(service& s, const std::string& id, int now) {
    menu_item all{.words = L"Rating"};
    for (int i = 5; i >= 0; --i)
        all.more.push_back({.words = i ? std::wstring(static_cast<size_t>(i), L'★') : L"No rating", .run = [&s, id, i, now] { if (i != now) s.rate(id, i, now); }, .checked = i == now});
    return all;
}

menu of_album(const page_tools& t, const album& a, bool to_album, bool to_artist) {
    auto& s = t.segno;
    const service::album_id id{a.id};
    menu m;
    add_play(m, s, play_word(s.live(), a.id, left_in(a)), is_playing_album(s.live(), a.id), [&s, a] { start(s, a); }, [&s, id] { s.play(id); });
    m.push_back({L"Shuffle", [&s, id, n = a.song_count] { shuffle(s, id, n); }});
    add_queue(m, s, id);
    m.push_back({});
    m.push_back(rating(s, a.id, a.rating));
    const std::string artist = artist_of(a.by);
    if (!to_album && (!to_artist || artist.empty())) return m;
    m.push_back({});
    if (to_album) m.push_back(show_album(t, a));
    if (to_artist && !artist.empty()) m.push_back(show_artist(t, artist, a.artist_name));
    return m;
}

} // namespace

menu album_menu(const page_tools& t, const album& a, bool to_artist) { return of_album(t, a, false, to_artist); }

menu playing_menu(const page_tools& t) {
    const auto& now = t.segno.live().now;
    if (!now || now->album_id.empty()) return {};
    return of_album(t, {.id = now->album_id, .name = now->album, .artist_name = now->artist, .by = {{now->artist, now->artist_id}}, .year = now->year,
        .cover = now->cover, .rating = now->album_rating}, true, true);
}

menu artist_menu(const page_tools& t, const artist& a) {
    using order = service::artist_order;
    auto& s = t.segno;
    const auto play = [&s, id = a.id](order o, bool mixed) { return [&s, id, o, mixed] { s.play_artist(id, o, mixed); }; };
    menu m{{L"Play", play(order::discography, false)}};
    if (a.album_count > 1) {
        m.push_back({L"Play newest", play(order::newest, false)});
        m.push_back({L"Play best rated", play(order::best, false)});
    }
    m.push_back({L"Shuffle", play(order::discography, true)});
    m.push_back({L"Play next", [&s, id = a.id] { s.play_artist_next(id); }});
    m.push_back({L"Add to queue", [&s, id = a.id] { s.append_artist(id); }});
    return m;
}

menu playlist_menu(const page_tools& t, const playlist& l) {
    auto& s = t.segno;
    const service::playlist_id id{l.id};
    const auto& now = s.live();
    const bool in_queue = now.now && !l.id.empty() && now.playlist_id == l.id;
    const auto play = [&s, id] { s.play(id); };
    menu m;
    if (!l.song_count) return m;
    add_play(m, s, !in_queue ? L"Play" : now.state == live::state::playing ? L"Pause" : L"Resume", in_queue, play, play);
    m.push_back({L"Shuffle", [&s, id, n = l.song_count] { shuffle(s, id, n); }});
    add_queue(m, s, id);
    return m;
}

menu song_menu(const page_tools& t, const std::vector<const song*>& songs, std::function<void()> play, bool to_album) {
    if (songs.empty()) return {};
    service::song_ids ids;
    for (const song* one : songs) ids.ids.push_back(one->id);
    menu m;
    if (songs.size() > 1) {
        const auto count = count_of(static_cast<int>(songs.size()), L"song");
        add_queue(m, t.segno, ids, L"Play " + count + L" next", L"Add " + count + L" to queue");
        return m;
    }
    m.push_back({L"Play", std::move(play)});
    add_queue(m, t.segno, ids);
    const song& s = *songs.front();
    const std::string artist = artist_of(s.by);
    to_album = to_album && !s.album_id.empty();
    if (to_album || !artist.empty()) m.push_back({});
    if (to_album) m.push_back(show_album(t, album_of(s)));
    if (!artist.empty()) m.push_back(show_artist(t, artist, s.artist_name));
    return m;
}

menu queue_menu(const page_tools& t, const song_list& list, size_t line) {
    auto& s = t.segno;
    const auto& of = list.lines()[line];
    const auto rows = list.rows_of(line);
    const auto edit = t.arrives<outcome>(t.alive, [](outcome) {}); // a line for the user comes by itself
    menu m;
    if (of.is_song()) m.push_back({L"Play", [&s, row = service::queue_row{of.index, of.song_id}] { s.jump_to(row); }});
    // Right after the playing song, which stays where it is.
    auto next = rows;
    const int now = s.live().current;
    std::erase_if(next, [&](const auto& r) { return static_cast<int>(r.index) == now; });
    m.push_back({L"Play next", [&s, next, to = index_in_gap(next, static_cast<size_t>(now + 1)), edit, life = t.alive] { if (!next.empty()) s.move_rows(next, to, life, edit); }});
    if (!of.is_song()) {
        service::song_ids from_here;
        for (size_t i = line; i < list.lines().size(); ++i)
            if (list.lines()[i].is_song()) from_here.ids.push_back(list.lines()[i].song_id);
        m.push_back({L"New queue from here", [&s, from_here] { s.play(from_here); }});
    }
    m.push_back({});
    if (const song* const one = rows.empty() || rows.front().index >= s.live().entries.size() ? nullptr : s.live().entries[rows.front().index].song) {
        const std::string artist = artist_of(one->by);
        if (!one->album_id.empty()) m.push_back(show_album(t, album_of(*one)));
        if (!artist.empty()) m.push_back(show_artist(t, artist, one->artist_name));
        if (m.back().run) m.push_back({});
    }
    m.push_back({.words = !of.is_song() ? L"Remove album from queue" : rows.size() > 1 ? L"Remove " + count_of(static_cast<int>(rows.size()), L"song") + L" from queue" : L"Remove from queue",
        .run = [&s, rows, edit, life = t.alive] { s.remove_rows(rows, life, edit); }, .keys = of.is_song() ? L"Del" : L""});
    return m;
}

song_list::actions queue_actions(const page_tools& t, const song_scroll& of) {
    return {.play = [&t](const song_line& line) { t.segno.jump_to({line.index, line.song_id}); }, .menu_of = [&t, &of](size_t line) { return queue_menu(t, of.rows(), line); }};
}

} // namespace segno
