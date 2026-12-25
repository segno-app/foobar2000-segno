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

std::function<void()> play_artist(const page_tools& t, const artist& a, service::artist_order o, bool mixed = false) {
    return [&s = t.segno, id = a.id, o, mixed] { s.play_artist(id, o, mixed); };
}
void add_best(menu& m, const page_tools& t, const artist& a) {
    if (a.album_count < 2) return;
    m.push_back({L"Play newest", play_artist(t, a, service::artist_order::newest)});
    m.push_back({L"Play best rated", play_artist(t, a, service::artist_order::best)});
}
void add_artist_to_queue(menu& m, const page_tools& t, const artist& a) {
    m.push_back({L"Play next", [&s = t.segno, id = a.id] { s.play_artist_next(id); }});
    m.push_back({L"Add to queue", [&s = t.segno, id = a.id] { s.append_artist(id); }});
}

menu_item rating(service& s, const std::string& id, int now) {
    menu_item all{.words = L"Rating"};
    for (int i = 5; i >= 0; --i)
        all.more.push_back({.words = i ? std::wstring(static_cast<size_t>(i), L'★') : L"No rating", .run = [&s, id, i, now] { if (i != now) s.rate(id, i, now); }, .checked = i == now});
    return all;
}

menu of_album(const page_tools& t, const album& a, bool to_album, bool to_artist, bool with_rating = true) {
    auto& s = t.segno;
    const service::album_id id{a.id};
    menu m;
    add_play(m, s, play_word(s.live(), a.id, left_in(a)), is_playing_album(s.live(), a.id), [&s, a] { start(s, a); }, [&s, id] { s.play(id); });
    m.push_back({L"Shuffle", [&s, id, n = a.song_count] { shuffle(s, id, n); }});
    add_queue(m, s, id);
    if (with_rating) m.push_back({}), m.push_back(rating(s, a.id, a.rating));
    const std::string artist = artist_of(a.by);
    if (!to_album && (!to_artist || artist.empty())) return m;
    m.push_back({});
    if (to_album) m.push_back(show_album(t, a));
    if (to_artist && !artist.empty()) m.push_back(show_artist(t, artist, a.artist_name));
    return m;
}

// Segno cannot bring it back. The queue made from it plays on.
question delete_playlist(const page_tools& t, const playlist& l) {
    return {.title = L"Delete “" + l.name + L"”?", .lines = {L"The playlist disappears on all your devices. Its songs stay in the library."}, .button = L"Delete",
        .run = [&t, id = l.id, version = l.version](std::wstring, service::life to, told then) {
            t.segno.delete_playlist(id, version, std::move(to), [then, gone = t.arrives<outcome>(t.alive, [&t, id](outcome o) { if (o == outcome::done) t.forget_playlist(id); })](outcome o) {
                then(o); // the dialog closes first
                gone(o);
            });
        }};
}

} // namespace

menu album_menu(const page_tools& t, const album& a, bool to_artist) { return of_album(t, a, false, to_artist); }

menu playing_menu(const page_tools& t) {
    const auto& now = t.segno.live().now;
    if (!now || now->album_id.empty()) return {};
    return of_album(t, {.id = now->album_id, .name = now->album, .artist_name = now->artist, .by = {{now->artist, now->artist_id}}, .year = now->year,
        .cover = now->cover, .rating = now->album_rating}, true, true, album_plays(t.segno.live()));
}

menu artist_menu(const page_tools& t, const artist& a) {
    menu m{{L"Play", play_artist(t, a, service::artist_order::discography)}};
    add_best(m, t, a);
    m.push_back({L"Shuffle", play_artist(t, a, service::artist_order::discography, true)});
    add_artist_to_queue(m, t, a);
    return m;
}

menu artist_ways(const page_tools& t, const artist& a) {
    menu m;
    add_best(m, t, a);
    add_artist_to_queue(m, t, a);
    return m;
}

menu playlist_menu(const page_tools& t, const playlist& l) {
    auto& s = t.segno;
    const service::playlist_id id{l.id};
    const auto play = [&s, id] { s.play(id); };
    menu m;
    if (l.song_count) {
        add_play(m, s, play_word(s.live(), l), is_playing_playlist(s.live(), l.id), play, play);
        m.push_back({L"Shuffle", [&s, id, n = l.song_count] { shuffle(s, id, n); }});
        add_queue(m, s, id);
    }
    if (l.read_only) return m;
    if (!m.empty()) m.push_back({});
    m.push_back({L"Delete playlist…", [&t, l] { t.ask(delete_playlist(t, l)); }});
    return m;
}

menu playlist_ways(const page_tools& t, const playlist& l) {
    auto& s = t.segno;
    menu m;
    if (play_word(s.live(), l) != L"Play") m.push_back({L"Play from start", [&s, id = service::playlist_id{l.id}] { s.play(id); }});
    add_queue(m, s, service::playlist_id{l.id});
    return m;
}

menu album_ways(const page_tools& t, const album& a) {
    auto& s = t.segno;
    menu m;
    if (play_word(s.live(), a.id, left_in(a)) != L"Play") m.push_back({L"Play from start", [&s, id = service::album_id{a.id}] { s.play(id); }});
    add_queue(m, s, service::album_id{a.id});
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
    // The menu can stay open while another device makes another queue the live one: these rows are not for that one (REQ-QUE-03).
    const auto here = [&s, queue = s.live().queue_id](std::function<void()> run) {
        return [&s, queue, run = std::move(run)] {
            if (s.live().queue_id == queue) run();
            else s.give_up_edit();
        };
    };
    menu m;
    if (of.is_song()) m.push_back({L"Play", here([&s, row = service::queue_row{of.index, of.song_id}] { s.jump_to(row); })});
    // Right after the song that plays by then, which stays where it is.
    m.push_back({L"Play next", here([&s, rows, edit, life = t.alive] {
        auto next = rows;
        const int now = s.live().current;
        std::erase_if(next, [&](const auto& r) { return static_cast<int>(r.index) == now; });
        if (!next.empty()) s.move_rows(next, index_in_gap(next, static_cast<size_t>(now + 1)), life, edit);
    })});
    if (!of.is_song()) {
        service::song_ids from_here;
        for (size_t i = line; i < list.lines().size(); ++i)
            if (list.lines()[i].is_song()) from_here.ids.push_back(list.lines()[i].song_id);
        m.push_back({L"New queue from here", here([&s, from_here] { s.play(from_here); })});
    }
    m.push_back({});
    if (const song* const one = rows.empty() || rows.front().index >= s.live().entries.size() ? nullptr : s.live().entries[rows.front().index].song) {
        const std::string artist = artist_of(one->by);
        if (!one->album_id.empty()) m.push_back(show_album(t, album_of(*one)));
        if (!artist.empty()) m.push_back(show_artist(t, artist, one->artist_name));
        if (m.back().run) m.push_back({});
    }
    m.push_back({.words = !of.is_song() ? L"Remove album from queue" : rows.size() > 1 ? L"Remove " + count_of(static_cast<int>(rows.size()), L"song") + L" from queue" : L"Remove from queue",
        .run = here([&s, rows, edit, life = t.alive] { s.remove_rows(rows, life, edit); }), .keys = of.is_song() ? L"Del" : L""});
    return m;
}

} // namespace segno
