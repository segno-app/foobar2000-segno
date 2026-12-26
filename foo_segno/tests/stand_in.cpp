#include "stand_in.h"
#include "look/cover_colours.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <cwctype>
#include <iterator>
#include <utility>

using namespace segno;

static std::string plain(const std::wstring& words) {
    std::string all;
    for (const wchar_t c : words) all += static_cast<char>(c);
    return all;
}

stand_in::stand_in(int album_count, bool signed_in) : state(signed_in ? connection::online : connection::signed_out) {
    const auto& few = invented_albums();
    for (int i = 0; i < album_count; ++i) {
        segno::album a = few[static_cast<size_t>(i) % few.size()];
        if (const auto round = static_cast<size_t>(i) / few.size()) {
            const auto n = "." + std::to_string(round + 1);
            a.id += n;
            a.cover.id += n; // a picture of its own, so that the load is as with real ones
            a.name += L" " + std::to_wstring(round + 1);
            a.year = a.original_year = 1960 + (i * 7) % 65;
        }
        all.push_back(std::move(a));
    }
    now.devices = {{"here", L"Studio", L"foobar2000", true, device_kind::desktop, true}, {"phone", L"Pixel 9", L"Segno", false, device_kind::phone},
        {"kitchen", L"Kitchen", L"Segno", false, device_kind::web}};
    lists = {{.id = "p1", .name = L"Road Trip", .song_count = 9, .duration = 2820000, .cover = {"17"}, .read_only = false, .version = 7},
        {.id = "p2", .name = L"Quiet Mornings", .song_count = 9, .duration = 2820000, .mosaic = {all[1].cover, all[2].cover, all[3].cover, all[4].cover}},
        {.id = "p3", .name = L"Someday", .read_only = false}};
    // Earlier queues: the live one, one that stopped in its third album of eight, one of a single album, one that was played to its end.
    const auto queue = [&](const char* id, const wchar_t* title, int64_t minutes_ago, std::optional<device_kind> by, const wchar_t* device, size_t from, size_t count, int resume, int songs) {
        segno::earlier_queue q{.id = id, .title = title, .played_at = (std::time(nullptr) - minutes_ago * 60) * 1000, .played_by = by, .device = device, .resume = resume, .done = songs};
        for (size_t i = from; i < from + count && i < all.size(); ++i) q.albums.push_back({all[i].name, all[i].cover, all[i].song_count});
        q.shown_from = std::max(0, resume - 1), q.shown_to = std::min(static_cast<int>(q.albums.size()), q.shown_from + 6);
        q.finished = resume < 0;
        queues.push_back(std::move(q));
    };
    queue("q", L"The Long Red Hour, Night Swim", 0, device_kind::desktop, L"", 25, 1, 0, 3);
    queue("q-road", L"Sunday walk", 17, device_kind::phone, L"Pixel 9", 0, 9, 2, 3);
    queue("q-one", L"Terraces", 200, device_kind::desktop, L"", 24, 1, 0, 5);
    queue("q-old", L"", 60 * 24 * 3, std::nullopt, L"", 10, 4, -1, 0);
    // The song that the player bar of the designs shows.
    if (auto* const red = find("a-red")) start(static_cast<size_t>(red - all.data()), 3, 112000, true);
}

int stand_in::count(std::string_view start) const {
    return static_cast<int>(std::ranges::count_if(done, [&](const std::string& d) { return d.starts_with(start); }));
}

void stand_in::later(life to, std::function<void()> f) { m_letters.push_back({m_time + delay, std::move(to), std::move(f)}); }

void stand_in::tell(change c) {
    for (const auto& l : m_listeners)
        later(l.of, [f = l.f, c] { f(c); });
}

void stand_in::pass(double seconds) {
    m_time += seconds;
    if (now.state == live::state::playing && now.now) {
        m_place += seconds * 1000;
        if (m_place >= static_cast<double>(now.now->duration)) {
            if (now.can_go_next) set_song(now.current + 1, 0);
            else now.state = live::state::paused;
            tell(change::live);
        }
    }
    // What is asked while they are given waits for the next call.
    std::vector<letter> due;
    for (auto l = m_letters.begin(); l != m_letters.end();) {
        if (l->at > m_time) {
            ++l;
            continue;
        }
        due.push_back(std::move(*l));
        l = m_letters.erase(l);
    }
    for (const letter& l : due)
        if (!l.to.expired()) l.give();
}

template <class T, class F>
void stand_in::give(mood m, life to, segno::done<T> f, F make) {
    later(std::move(to), [m, f = std::move(f), make = std::move(make)] {
        if (m == mood::answers) f({make(), false});
        else f({std::nullopt, m == mood::gone});
    });
}

template <class T, class F, class C>
void stand_in::give_long(life to, segno::done<T> f, F make, C cut) {
    if (library != mood::answers) return give(library, std::move(to), std::move(f), std::move(make));
    later(to, [this, f, make, cut] {
        T first = make();
        cut(first, beginning);
        f({std::move(first), false, true});
    });
    const double usual = std::exchange(delay, delay + rest_later);
    give(rest, std::move(to), std::move(f), std::move(make));
    delay = usual;
}

segno::album* stand_in::find(std::string_view id) {
    const auto a = std::ranges::find(all, id, &album::id);
    return a == all.end() ? nullptr : &*a;
}

// ---- What plays -------------------------------------------------------------------------------------------------------

void stand_in::start(size_t which, int row, int64_t ms, bool playing) {
    m_queue = invented_songs(all[which]);
    // Another album after it, as in the design of the queue.
    if (const auto* const next = find("a-23"); next && next != &all[which])
        for (auto& s : invented_songs(*next)) m_queue.push_back(std::move(s));
    now.queue_id = "q";
    now.entries.clear();
    for (const auto& s : m_queue) now.entries.push_back({s.id, s.album_id, &s});
    now.state = playing ? live::state::playing : live::state::paused;
    now.here = true;
    set_song(row, ms);
}

void stand_in::set_song(int row, int64_t ms) {
    const segno::song& s = m_queue[static_cast<size_t>(row)];
    const segno::album* const a = find(s.album_id);
    now.current = row;
    now.can_go_back = true;
    now.can_go_next = row + 1 < static_cast<int>(m_queue.size());
    now.now = live::playing{s.id, s.album_id, a->by.front().artist_id, s.title, s.artist_name, s.album_name, s.year, s.cover, a->rating, s.duration};
    m_place = static_cast<double>(ms);
}

void stand_in::press(button b) {
    done.push_back("press " + std::to_string(static_cast<int>(b)));
    if (b == button::play && now.now) now.state = live::state::playing;
    if (b == button::pause) now.state = live::state::paused;
    if (b == button::next && now.can_go_next) set_song(now.current + 1, 0);
    if (b == button::previous) set_song(std::max(0, now.current - (m_place < 3000)), 0);
    tell(change::live);
}

void stand_in::seek(int64_t ms) {
    done.push_back("seek " + std::to_string(ms));
    m_place = static_cast<double>(ms);
    tell(change::live);
}

void stand_in::jump(size_t index) {
    done.push_back("jump " + std::to_string(index));
    set_song(static_cast<int>(index), 0);
    now.state = live::state::playing;
    tell(change::live);
}

// ---- Edits of the rows that were seen

bool stand_in::still_there(const std::vector<queue_row>& rows) const {
    return std::ranges::all_of(rows, [&](const queue_row& r) { return r.index < now.entries.size() && now.entries[r.index].song_id == r.song_id; });
}

static std::vector<size_t> indices_of(const std::vector<service::queue_row>& rows) {
    std::vector<size_t> all;
    for (const auto& r : rows) all.push_back(r.index);
    return all;
}

void stand_in::jump_to(queue_row row) {
    if (still_there({row})) jump(row.index);
}

void stand_in::remove_rows(std::vector<queue_row> rows, life to, segno::told then) {
    const bool same = still_there(rows);
    if (same) remove(indices_of(rows));
    later(std::move(to), [then, same] { then(same ? outcome::done : outcome::changed); });
}

void stand_in::move_rows(std::vector<queue_row> rows, size_t at, life to, segno::told then) {
    const bool same = still_there(rows);
    if (same) move(indices_of(rows), at);
    else done.push_back("refused");
    later(std::move(to), [then, same] { then(same ? outcome::done : outcome::changed); });
}

// "a-red", "p1", "a-red-1 a-red-2"
static std::string name_of(const service::music& m) {
    if (const auto* const a = std::get_if<service::album_id>(&m)) return a->id;
    if (const auto* const p = std::get_if<service::playlist_id>(&m)) return p->id;
    std::string all;
    for (const auto& id : std::get<service::song_ids>(m).ids) all += (all.empty() ? "" : " ") + id;
    return all;
}

void stand_in::play(music m, size_t index, int64_t ms) {
    now.dj.reset();
    done.push_back("play " + name_of(m) + " " + std::to_string(index) + " " + std::to_string(ms));
    now.playlist_id = std::holds_alternative<playlist_id>(m) ? name_of(m) : "";
    if (const auto* const a = std::get_if<album_id>(&m); a && find(a->id)) start(static_cast<size_t>(find(a->id) - all.data()), static_cast<int>(index), ms, true);
    else if (auto songs = songs_of(m); index < songs.size()) {
        m_queue = std::move(songs);
        now.queue_id = "q" + std::to_string(done.size());
        now.state = live::state::playing;
        now.entries.clear();
        for (const auto& s : m_queue) now.entries.push_back({s.id, s.album_id, &s});
        set_song(static_cast<int>(index), ms);
    }
    tell(change::live);
}

void stand_in::play_artist(std::string id, artist_order o, bool mixed) {
    done.push_back("play artist " + id + " " + std::to_string(static_cast<int>(o)) + (mixed ? " mixed" : ""));
}

void stand_in::play_on(std::string device) {
    done.push_back("on " + device);
    now.moving_to = device;
    tell(change::live);
    m_letters.push_back({m_time + 2 * delay, m_alive, [this, device] {
        now.moving_to.clear();
        now.lost.reset();
        for (auto& d : now.devices) {
            d.plays = d.id == device;
            if (!d.plays) continue;
            now.here = d.here;
            now.elsewhere = d.here ? L"" : d.name;
            now.elsewhere_kind = d.kind;
        }
        now.state = live::state::playing;
        tell(change::live);
    }});
}

// ---- Edits of the queue -----------------------------------------------------------------------------------------------

std::vector<segno::song> stand_in::songs_of(const music& m) {
    std::vector<segno::song> songs;
    if (const auto* const ids = std::get_if<song_ids>(&m)) {
        for (const auto& id : ids->ids)
            for (auto& s : invented_songs(*find(std::string_view(id).substr(0, id.rfind('-')))))
                if (s.id == id) songs.push_back(std::move(s));
    } else if (const auto* const a = std::get_if<album_id>(&m)) songs = invented_songs(*find(a->id));
    else if (const auto l = std::ranges::find(lists, std::get<playlist_id>(m).id, &playlist::id); l == lists.end() || l->song_count) songs = playlist_songs();
    return songs;
}

void stand_in::put(std::vector<segno::song> songs, size_t at) {
    m_queue.insert(m_queue.begin() + static_cast<ptrdiff_t>(at), songs.begin(), songs.end());
    now.entries.clear();
    for (const auto& s : m_queue) now.entries.push_back({s.id, s.album_id, &s});
    if (now.queue_id.empty()) now.queue_id = "q" + std::to_string(done.size());
    if (static_cast<int>(at) <= now.current) now.current += static_cast<int>(songs.size());
    now.can_go_next = now.current + 1 < static_cast<int>(m_queue.size());
    tell(change::live);
}

void stand_in::play_next(music m) {
    done.push_back("next " + name_of(m));
    put(songs_of(m), static_cast<size_t>(now.current + 1));
}

void stand_in::append(music m) {
    done.push_back("append " + name_of(m));
    put(songs_of(m), m_queue.size());
}

void stand_in::insert_at(source of, queue_gap gap, life to, segno::told then) {
    const auto is = [&](size_t row, const std::string& id) { return row < now.entries.size() ? now.entries[row].song_id == id : id.empty(); };
    const bool same = is(gap.at, gap.after) && (gap.at ? is(gap.at - 1, gap.before) : gap.before.empty());
    if (same) {
        std::vector<segno::song> songs;
        std::string name;
        if (const auto* const artist = std::get_if<artist_id>(&of)) {
            name = artist->id;
            for (const auto& a : all)
                if (a.by.front().artist_id == artist->id) std::ranges::copy(invented_songs(a), std::back_inserter(songs));
        } else
            std::visit([&](const auto& one) {
                if constexpr (std::is_constructible_v<music, decltype(one)>) name = name_of(one), songs = songs_of(one);
            }, of);
        done.push_back("insert " + name + " " + std::to_string(gap.at));
        put(std::move(songs), gap.at);
    }
    later(std::move(to), [then, same] { then(same ? outcome::done : outcome::changed); });
}
void stand_in::give_up_edit() {
    done.push_back("give up");
    said = L"The queue changed meanwhile, so nothing was done";
    tell(change::notice);
}

void stand_in::empty() {
    m_queue.clear();
    now.entries.clear();
    now.now.reset();
    now.queue_id.clear();
    now.current = -1;
    now.state = live::state::paused;
    now.can_go_next = now.can_go_back = false;
    tell(change::live);
}

static std::string numbers(const std::vector<size_t>& rows) {
    std::string all;
    for (const size_t r : rows) all += " " + std::to_string(r);
    return all;
}

void stand_in::remove(std::vector<size_t> rows) {
    done.push_back("remove" + numbers(rows));
    const int before = now.current;
    for (auto r = rows.rbegin(); r != rows.rend(); ++r) {
        m_queue.erase(m_queue.begin() + static_cast<ptrdiff_t>(*r));
        if (static_cast<int>(*r) < before) --now.current;
    }
    put({}, m_queue.size());
}

void stand_in::move(std::vector<size_t> rows, size_t to) {
    done.push_back("move" + numbers(rows) + " to " + std::to_string(to));
    const std::string playing = now.now ? now.now->song_id : "";
    std::vector<segno::song> moved;
    for (const size_t r : rows) moved.push_back(m_queue[r]);
    for (auto r = rows.rbegin(); r != rows.rend(); ++r) m_queue.erase(m_queue.begin() + static_cast<ptrdiff_t>(*r));
    now.current = -1;
    put(std::move(moved), to);
    for (size_t i = 0; i < m_queue.size(); ++i)
        if (m_queue[i].id == playing) now.current = static_cast<int>(i);
}

// ---- DJs, and whole queues --------------------------------------------------------------------------------------------

static const std::vector<dj>& invented_djs() {
    static const std::vector<dj> all{{"liked", L"Liked", L"Your best rated albums", dj::sign::heart}, {"fresh", L"Fresh", L"What came into the library last", dj::sign::sparkle},
        {"energy", L"Energy", L"Loud and fast", dj::sign::bolt}, {"calm", L"Calm", L"For a quiet evening", dj::sign::leaf}, {"any", L"Anything", L"The whole library", dj::sign::waves}};
    return all;
}

void stand_in::djs(life to, segno::done<std::vector<dj>> f) {
    done.push_back("djs");
    give(library, std::move(to), std::move(f), [] { return invented_djs(); });
}

void stand_in::play_dj(std::string id) {
    done.push_back("dj " + id);
    now.dj = live::playing_dj{id, std::ranges::find(invented_djs(), id, &dj::id)->name};
    start(done.size() % all.size(), 0, 0, true);
    tell(change::live);
}

void stand_in::skip_album(life to, segno::told then) {
    done.push_back("skip album");
    later(std::move(to), [this, then] {
        start(done.size() % all.size(), 0, 0, true);
        tell(change::live);
        then(outcome::done);
    });
}

void stand_in::dislike_album(std::string id, life to, segno::told then) {
    said = L"“" + find(id)->name + L"” will not play on " + now.dj->name + L" again";
    can_undo = dislike{now.dj->id, id};
    tell(change::notice);
    skip_album(std::move(to), std::move(then));
    done.push_back("dislike " + id);
}

void stand_in::undo(dislike what) {
    done.push_back("undo " + what.dj_id + " " + what.album_id);
    said = L"“" + find(what.album_id)->name + L"” may play on " + now.dj->name + L" again";
    can_undo.reset();
    tell(change::notice);
}

void stand_in::save_queue(std::wstring name, std::string queue_id, life to, segno::told then) {
    done.push_back("save " + queue_id + " " + plain(name));
    later(std::move(to), [then, o = saving] { then(o); });
}

void stand_in::shuffle(bool on) {
    done.push_back(on ? "shuffle on" : "shuffle off");
    now.shuffle = on;
    tell(change::live);
}

void stand_in::repeat(enum live::repeat r) {
    done.push_back("repeat " + std::to_string(static_cast<int>(r)));
    now.repeat = r;
    tell(change::live);
}

void stand_in::rate(std::string id, int rating, int was) {
    done.push_back("rate " + id + " " + std::to_string(rating) + " " + std::to_string(was));
    m_rated = {id, library == mood::answers ? rating : was};
    if (auto* const a = find(id)) a->rating = m_rated.rating;
    if (now.now && now.now->album_id == id) now.now->album_rating = m_rated.rating;
    tell(change::rating);
}

// ---- The library ------------------------------------------------------------------------------------------------------

std::vector<segno::album> stand_in::sorted(album_order o) const {
    auto list = all;
    if (o == album_order::title) std::ranges::stable_sort(list, {}, &album::name);
    if (o == album_order::released || o == album_order::best_new) std::ranges::stable_sort(list, std::greater{}, &album::original_year);
    if (o == album_order::best_new) std::erase_if(list, [](const auto& a) { return a.rating < 4; });
    if (o == album_order::added) std::ranges::reverse(list); // recently played is in the order of the designs
    return list;
}

void stand_in::albums(album_order o, life to, segno::done<album_list> f) {
    done.push_back("albums " + std::to_string(static_cast<int>(o)));
    give_long(std::move(to), std::move(f), [this, o] {
        album_list l{sorted(o), {}};
        for (size_t i = 0; i < l.albums.size(); ++i) {
            const auto& a = l.albums[i];
            const std::wstring text = o == album_order::title ? a.name.substr(0, 1)
                : o == album_order::released || o == album_order::best_new ? std::to_wstring(a.original_year)
                : i < 9 ? L"This Week" : i < 40 ? L"Earlier in December" : L"November";
            if (l.headings.empty() || l.headings.back().text != text) l.headings.push_back({i, text});
        }
        return l;
    }, [](album_list& l, size_t most) {
        if (l.albums.size() > most) l.albums.resize(most);
        std::erase_if(l.headings, [&](const heading& h) { return h.start >= l.albums.size(); });
    });
}

void stand_in::shelf(album_order o, int most, life to, segno::done<album_list> f) {
    done.push_back("shelf " + std::to_string(static_cast<int>(o)));
    give(library, std::move(to), std::move(f), [this, o, most] {
        album_list l{sorted(o), {}};
        if (l.albums.size() > static_cast<size_t>(most)) l.albums.resize(static_cast<size_t>(most));
        return l;
    });
}

// ---- Search -----------------------------------------------------------------------------------------------------------

static bool has(std::wstring name, std::wstring words) {
    for (auto* const one : {&name, &words}) std::ranges::transform(*one, one->begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return name.find(words) != std::wstring::npos;
}

search_results stand_in::find_all(const std::wstring& words) const {
    search_results r;
    for (const auto& a : all_artists())
        if (has(a.name, words)) r.artists.push_back(a);
    for (const auto& a : all) {
        if (has(a.name, words)) r.albums.push_back(a);
        for (auto& s : invented_songs(a))
            if (has(s.title, words)) r.songs.push_back(std::move(s));
    }
    r.artists_total = static_cast<int>(r.artists.size());
    r.albums_total = static_cast<int>(r.albums.size());
    r.songs_total = static_cast<int>(r.songs.size());
    if (r.artists_total) r.best = result_kind::artists;
    else if (r.albums_total) r.best = result_kind::albums;
    else if (r.songs_total) r.best = result_kind::songs;
    return r;
}

template <class T>
static void keep(std::vector<T>& all, size_t from, size_t count) {
    all.erase(all.begin(), all.begin() + static_cast<ptrdiff_t>(std::min(from, all.size())));
    if (all.size() > count) all.resize(count);
}

void stand_in::search(std::wstring words, life to, segno::done<search_results> f) {
    done.push_back("search " + plain(words));
    give(library, std::move(to), std::move(f), [this, words] {
        auto r = find_all(words);
        keep(r.artists, 0, 20), keep(r.albums, 0, 20), keep(r.songs, 0, 20);
        return r;
    });
}

void stand_in::search_more(std::wstring words, result_kind kind, int offset, int count, life to, segno::done<search_results> f) {
    done.push_back("more " + std::to_string(static_cast<int>(kind)) + " " + std::to_string(offset));
    give(library, std::move(to), std::move(f), [this, words, kind, offset, count] {
        auto r = find_all(words);
        const auto from = static_cast<size_t>(offset), most = static_cast<size_t>(count);
        keep(r.artists, from, kind == result_kind::artists ? most : 0), keep(r.albums, from, kind == result_kind::albums ? most : 0), keep(r.songs, from, kind == result_kind::songs ? most : 0);
        return r;
    });
}

// ---- Artists and playlists --------------------------------------------------------------------------------------------

std::vector<segno::artist> stand_in::all_artists() const {
    std::map<std::wstring, segno::artist> found;
    for (const auto& a : all) {
        auto& r = found[a.artist_name];
        if (r.album_count++) continue;
        r.id = a.by.front().artist_id;
        r.name = a.artist_name;
        r.letter = a.artist_name.substr(0, 1);
        if (found.size() % 4) r.cover = a.cover; // some have no picture
    }
    std::vector<segno::artist> list;
    for (auto& [name, r] : found) list.push_back(std::move(r));
    return list;
}

void stand_in::artists(life to, segno::done<std::vector<segno::artist>> f) {
    give_long(std::move(to), std::move(f), [this] { return all_artists(); }, [](std::vector<segno::artist>& l, size_t most) {
        if (l.size() > most) l.resize(most);
    });
}

void stand_in::recent_artists(int most, life to, segno::done<std::vector<segno::artist>> f) {
    done.push_back("recent artists");
    const double usual = std::exchange(delay, delay + played_later);
    give(library == mood::answers ? recent : library, std::move(to), std::move(f), [this, most] {
        const auto known = all_artists();
        std::vector<segno::artist> list;
        for (const segno::album& a : sorted(album_order::played)) {
            const std::string id = a.by.front().artist_id;
            if (list.size() < static_cast<size_t>(most) && std::ranges::find(list, id, &segno::artist::id) == list.end())
                list.push_back(*std::ranges::find(known, id, &segno::artist::id));
        }
        return list;
    });
    delay = usual;
}

void stand_in::playlists(life to, segno::done<std::vector<playlist>> f) {
    give(library, std::move(to), std::move(f), [this] { return lists; });
}

void stand_in::read_playlist(std::string id, life to, segno::done<playlist_page> f) {
    done.push_back("playlist " + id);
    const auto one = std::ranges::find(lists, id, &playlist::id);
    give(one == lists.end() ? mood::gone : library, std::move(to), std::move(f), [this, id] {
        playlist_page p{*std::ranges::find(lists, id, &playlist::id), songs_of(playlist_id{id})};
        p.playlist.comment = L"For the long way north. What was good last time stays, and the rest is new.";
        return p;
    });
}

void stand_in::delete_playlist(std::string id, int64_t version, life to, segno::told then) {
    done.push_back("delete " + id + " " + std::to_string(version));
    later(std::move(to), [this, id, then] {
        if (deleting == outcome::done) std::erase_if(lists, [&](const auto& l) { return l.id == id; });
        else said = L"The playlist has changed. Try again.", tell(change::notice);
        then(deleting);
        tell(change::library);
    });
}

void stand_in::album(std::string id, life to, segno::done<album_page> f) {
    done.push_back("album " + id);
    give(library, std::move(to), std::move(f), [this, id] {
        album_page p{*find(id), {}};
        p.songs = invented_songs(p.album);
        p.album.genres = {L"Ambient", L"Folk", L"Electronic"};
        p.album.created = 1794600000000; // November 2026
        p.album.label = L"Low Orchard";
        p.album.catalogue = L"LOR 014";
        p.album.format = L"FLAC 24/96";
        p.album.play_count = 6;
        return p;
    });
}

void stand_in::artist(std::string id, life to, segno::done<artist_page> f) {
    done.push_back("artist " + id);
    give(library, std::move(to), std::move(f), [this, id] {
        artist_page p;
        p.artist.id = id;
        for (const auto& a : all)
            if (a.by.front().artist_id == id) p.albums.push_back(a), p.artist.name = a.artist_name, p.artist.cover = a.cover;
        std::ranges::stable_sort(p.albums, {}, &album::original_year);
        p.artist.album_count = static_cast<int>(p.albums.size());
        for (size_t i = 0; i < p.albums.size(); ++i) p.sections.push_back(i == 1 ? release::eps : release::albums);
        p.artist.genres = {L"Ambient", L"Chamber folk"};
        int rated = 0;
        for (const auto& a : p.albums) p.artist.song_count += a.song_count, p.artist.mean_rating += a.rating, rated += a.rating > 0;
        if (rated) p.artist.mean_rating /= rated;
        p.artist.play_count = 212, p.artist.last_played = std::time(nullptr) * 1000;
        return p;
    });
}

void stand_in::cover(const cover_id& id, int side, life to, segno::done<std::vector<uint32_t>> f) {
    done.push_back("cover " + id.id + " " + std::to_string(side));
    give(pictures, std::move(to), std::move(f), [name = id.id.substr(0, id.id.find('.')), side] {
        static std::map<std::pair<std::string, int>, std::vector<uint32_t>> drawn;
        auto& pixels = drawn[{name, side}];
        if (pixels.empty()) pixels = invented_cover(name, side);
        return pixels;
    });
}

void stand_in::waveform(std::string song_id, life to, segno::done<std::vector<float>> f) {
    done.push_back("waveform " + song_id);
    give(waveforms, std::move(to), std::move(f), [song_id] {
        // Parts of different strength, beats and noise, as the designs have them.
        constexpr double parts[][2] = {{0, .52}, {.07, .74}, {.2, .84}, {.31, .95}, {.44, .76}, {.55, .87}, {.63, .97}, {.78, .7}, {.84, .98}, {.95, .62}, {1.01, 0}};
        long long seed = song_id == "a-red-4" ? 71 : song_id == "a-light-2" ? 33 : static_cast<long long>(std::hash<std::string>{}(song_id) % 9999 + 1);
        std::vector<float> values;
        for (int k = 0; k < 200; ++k) {
            const double t = k / 200.0;
            size_t i = 0;
            while (parts[i + 1][0] <= t) ++i;
            const double from = parts[i][0], strength = parts[i][1];
            seed = seed * 16807 % 2147483647;
            const double swell = strength + (parts[i + 1][1] - strength) * .25 * (t - from) / (parts[i + 1][0] - from);
            const double beat = k % 4 == 0 ? 1.03 : k % 2 ? .91 : .96;
            const double v = swell * beat * (.88 + .16 * static_cast<double>(seed) / 2147483647) * (.93 + .07 * std::min(1.0, (t - from) / .02))
                * std::min({1.0, (1 - t) / .06, .45 + t / .03});
            values.push_back(static_cast<float>(std::clamp(v, .2, 1.0)));
        }
        return values;
    });
}

void stand_in::window_colors(std::string cover_id, life to, segno::done<segno::window_colors> f) {
    done.push_back("windowColors " + cover_id);
    if (colours == mood::gone) return later(std::move(to), [f = std::move(f)] { f({std::nullopt, true}); });
    if (colours == mood::fails || pictures == mood::fails) return later(std::move(to), [f = std::move(f)] { f({std::nullopt, false}); });
    if (const auto found = server_colors.find(cover_id); found != server_colors.end()) {
        const auto c = found->second;
        return later(std::move(to), [f = std::move(f), c] { f({c, false}); });
    }
    const auto to_rgb = [](const colour& c) -> rgb {
        const auto d = c.d2d();
        auto byte = [](float v) { return static_cast<uint8_t>(std::lround(std::clamp(v, 0.f, 1.f) * 255)); };
        return {byte(d.r), byte(d.g), byte(d.b)};
    };
    const std::string name = cover_id.substr(0, cover_id.find('.'));
    later(std::move(to), [name, to_rgb, f = std::move(f)] {
        static std::map<std::string, segno::window_colors> known;
        auto [at, fresh] = known.try_emplace(name);
        if (fresh) {
            const cover_palette p = cover_colours(invented_cover(name, cover_colours_side));
            const auto g = p.ground.d2d(), i = p.ink.d2d();
            at->second = {g.r + g.g + g.b > i.r + i.g + i.b, to_rgb(p.ground), to_rgb(p.ink), to_rgb(p.accent)};
        }
        f({at->second, false});
    });
}

// ---- Sign-in ----------------------------------------------------------------------------------------------------------

void stand_in::sign_in(std::wstring address, std::wstring user, std::wstring password, life to, std::function<void(sign_in_fault)> f) {
    done.push_back("sign in");
    const auto found = fault != sign_in_fault::none ? fault
        : address.find(L"://") == std::wstring::npos ? sign_in_fault::bad_address
        : address.find(L"music.example") == std::wstring::npos ? sign_in_fault::no_answer
        : password == L"wrong" || user.empty() ? sign_in_fault::wrong_credentials : sign_in_fault::none;
    later(std::move(to), [this, f = std::move(f), found] {
        if (found == sign_in_fault::none) {
            state = connection::online;
            tell(change::connection);
        }
        f(found);
    });
}

// The shape of foobar2000's menus: groups, a menu in a menu, a check, and one that is off.
foobar_menus stand_in::foobar_menus() {
    done.push_back("menu");
    const auto does = [this](std::string what) { return [this, what] { done.push_back(what); }; };
    segno::foobar_menus made{.open = {.words = L"Open…", .run = does("open"), .keys = L"Ctrl+O"}, .preferences = {.words = L"Preferences", .run = does("preferences"), .keys = L"Ctrl+P"}};
    made.groups = {{.words = L"File", .more = {made.open, {.words = L"Add files…", .run = does("add files")}, {}, made.preferences, {.words = L"Exit", .run = does("exit")}}},
        {.words = L"Edit", .more = {{.words = L"Undo"}, {.words = L"Selection"}}},
        {.words = L"Playback", .more = {{.words = L"Order", .more = {{.words = L"Default", .run = does("order"), .checked = true}, {.words = L"Random", .run = does("random")}}}, {.words = L"Stop", .run = does("stop")}}}};
    made.picture.assign(16 * 16, 0xffd09040);
    return made;
}

void stand_in::sign_out() {
    state = connection::signed_out;
    tell(change::connection);
}
