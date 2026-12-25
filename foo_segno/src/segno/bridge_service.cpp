#include "segno/bridge_service.h"

#include "segno/text.h"
#include "segno/words.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

namespace segno {
namespace {

using nlohmann::json;

const char* name_of(album_order order) {
    switch (order) {
    case album_order::released: return "released";
    case album_order::best_new: return "bestNew";
    case album_order::played: return "played";
    case album_order::title: return "title";
    case album_order::added: break;
    }
    return "added";
}

sign_in_fault fault_of(int32_t status) {
    switch (status) {
    case segno_ok: return sign_in_fault::none;
    case segno_no_answer: return sign_in_fault::no_answer;
    case segno_bad_address: return sign_in_fault::bad_address;
    case segno_not_segno: return sign_in_fault::not_segno;
    case segno_wrong_credentials: return sign_in_fault::wrong_credentials;
    case segno_too_many_attempts: return sign_in_fault::too_many_attempts;
    default: return sign_in_fault::other;
    }
}

json to_json(const cover_id& cover) {
    return cover.id.empty() ? json() : json{{"id", cover.id}, {"generated", cover.generated}};
}

template <class... F>
struct overloaded : F... {
    using F::operator()...;
};

} // namespace

bridge_service::bridge_service(host& h, sound& s, const std::optional<bridge_functions>& f, const component_facts& facts)
    : m_host(h), m_kept(facts.folder),
      m_bridge({
          .update =
              [this](std::string_view text) {
                  auto u = read_update(text);
                  // At once: a command that comes right after may need their file types.
                  if (const auto* songs = std::get_if<songs_update>(&u)) m_starts.learn(*songs);
                  later([this, u = std::move(u)]() mutable { take(std::move(u)); });
              },
          .player =
              [this](std::string_view text) {
                  later([this, c = read_command(text)] {
                      if (!m_own_id.empty()) m_player.command(c); // else of a session that is over: nothing sounds after it (REQ-SES-03)
                  });
              },
          .problem = [this](const std::string& what) { m_host.problem(what); },
      }),
      m_player(m_starts, s,
               {
                   .tell = [this](segno_player_event_kind kind, uint64_t start, uint64_t value) { m_bridge.tell(kind, start, value); },
                   .press =
                       [this](player::press p, int64_t ms) {
                           static constexpr const char* names[] = {"play", "playHere", "pause", "pauseHere", "next", "previous", "seek"};
                           json what{{"press", names[static_cast<int>(p)]}};
                           if (p == player::press::seek) what["ms"] = std::max<int64_t>(ms, 0);
                           m_bridge.press(what);
                       },
                   .can_go_next = [this] { return m_live.can_go_next; },
               }),
      m_covers(
          [this](const cover_id& id, int side, bool again, covers::came came) {
              json what{{"ask", "cover"}, {"cover", to_json(id)}, {"pixels", side}, {"again", again}};
              return m_bridge.ask(what, [came = std::move(came)](int32_t status, std::string_view, std::span<const uint8_t> bytes) {
                         came(status, {bytes.begin(), bytes.end()});
                     }) != 0;
          },
          [this](std::function<void()> what) { later(std::move(what)); }) {
    if (!f) return;
    std::error_code ignored;
    std::filesystem::create_directories(facts.folder, ignored);
    json config{{"installId", m_kept.install_id()}, {"name", facts.computer}, {"laptop", facts.laptop},
                {"version", facts.version},          {"folder", utf8(facts.folder.wstring())}};
    if (!facts.model.empty()) config["model"] = facts.model;
    if (!m_bridge.open(*f, config)) {
        m_host.problem("Segno Core did not start");
        return;
    }
    if (const auto kept = m_kept.read()) {
        const json sign_in = json::parse(*kept, nullptr, false);
        if (sign_in.is_object()) start(sign_in);
    }
}

bridge_service::~bridge_service() { quit(0); }

bool bridge_service::quit(uint32_t longest_ms) {
    if (!m_open->exchange(false)) return true; // from now on: what still comes is for nobody
    m_starts.allow(0, 0);
    const bool over = m_bridge.close(longest_ms);
    m_covers.stop();
    m_listeners.clear();
    return over;
}

void bridge_service::later(std::function<void()> f) {
    m_host.later([open = m_open, f = std::move(f)] {
        if (*open) f();
    });
}

// ---- What is so now

void bridge_service::listen(life l, std::function<void(change)> f) {
    m_listeners.push_back({std::move(l), std::make_shared<std::function<void(change)>>(std::move(f))});
}

void bridge_service::tell(change c) {
    std::erase_if(m_listeners, [](const listener& l) { return l.whose.expired(); });
    const auto now = m_listeners; // one that hears it may bring others or take them away
    for (const auto& l : now)
        if (const auto held = l.whose.lock()) (*l.hears)(c);
}

void bridge_service::tell_later(change c) {
    later([this, c] { tell(c); });
}

void bridge_service::say(std::wstring notice) {
    if (notice.empty()) return;
    m_notice = std::move(notice);
    tell(change::notice);
}

void bridge_service::take(update u) {
    if (m_own_id.empty()) return; // of a session that is over
    std::visit(overloaded{
                   [](nothing_new) {},
                   [this](segno::connection c) {
                       if (c == segno::connection::signed_out) return end_session(true); // REQ-SES-04
                       m_connection = c;
                       tell(change::connection);
                   },
                   [this](live_update& l) { take_live(std::move(l)); },
                   [this](songs_update& s) { take_songs(std::move(s)); },
                   [this](accent a) {
                       m_colour = a;
                       tell(change::colour);
                   },
                   [this](rated_update& r) {
                       if (m_live.now && m_live.now->album_id == r.album_id) m_live.now->album_rating = r.rating;
                       m_rated = {std::move(r.album_id), r.rating};
                       tell(change::rating);
                   },
                   [this](library_changed) { tell(change::library); },
                   [this](notice_update& n) {
                       if (n.no_output && m_player.has_refused()) return; // there is an output: a file of the user's own has it (FB-PLY-04)
                       say(std::move(n.text));
                   },
               },
               u);
}

void bridge_service::take_live(live_update u) {
    m_live = std::move(u.live);
    m_place = u.place;
    auto& l = m_live;
    if (u.here) {
        l.current = u.here->index;
        m_place = u.here->place;
        l.state = u.here->playing ? live::state::playing : live::state::paused;
        if (!l.now || l.now->song_id != u.here->song_id) l.now = live::playing{.song_id = u.here->song_id};
    }
    l.here = u.here.has_value() || (!m_own_id.empty() && u.holder_id == m_own_id);
    if (!l.here) l.elsewhere = std::move(u.holder_name);
    // After an edit the core's index can still count in the list before it: the nearest row with the same song is meant.
    if (l.now && l.current >= 0) {
        const auto distance = [&](size_t row) { return std::abs(static_cast<int64_t>(row) - l.current); };
        std::optional<size_t> best;
        for (size_t i = 0; i < l.entries.size(); ++i)
            if (l.entries[i].song_id == l.now->song_id && (!best || distance(i) < distance(*best))) best = i;
        if (best) l.current = static_cast<int>(*best);
    }
    if (l.current >= static_cast<int>(l.entries.size())) l.current = -1;
    join();
    tell(change::live);
}

void bridge_service::take_songs(songs_update u) {
    m_songs.clear();
    for (auto& s : u.songs) m_songs.emplace(s.song.id, std::move(s.song));
    m_missing = std::move(u.missing);
    join();
    tell(change::live);
}

void bridge_service::join() {
    for (auto& e : m_live.entries) {
        const auto found = m_songs.find(e.song_id);
        e.song = found == m_songs.end() ? nullptr : &found->second;
        e.missing = std::ranges::find(m_missing, e.song_id) != m_missing.end();
    }
    auto& now = m_live.now;
    if (!now || !now->title.empty()) return;
    // This computer plays a song that Segno's live view does not have yet.
    if (const auto found = m_songs.find(now->song_id); found != m_songs.end()) {
        const song& s = found->second;
        const std::string artist = s.by.empty() ? std::string() : s.by.front().artist_id;
        *now = {s.id, s.album_id, artist, s.title, s.artist_name, s.album_name, s.year, s.cover, 0, s.duration};
        if (m_rated.id == s.album_id) now->album_rating = m_rated.rating;
    }
}

// ---- Sign-in

void bridge_service::start(const json& sign_in) {
    const std::string id = sign_in.value("deviceId", "");
    if (id.empty() || !m_bridge.start(sign_in)) return m_host.problem("the kept sign-in cannot be used");
    m_own_id = id;
    m_account = words::account(wide(sign_in.value("userName", "")), wide(sign_in.value("serverName", "")));
    m_refused_there = false;
    ++m_session;
    m_connection = segno::connection::connecting;
    tell_later(change::connection);
}

void bridge_service::forget() {
    m_own_id.clear();
    ++m_session;
    m_connection = segno::connection::signed_out;
    m_live = {};
    m_place = {};
    m_songs.clear();
    m_missing.clear();
    m_colour.reset();
    m_rated = {};
    m_known = {};
    m_player.command({player_command::does::stop});
    tell_later(change::connection);
    tell_later(change::live);
    tell_later(change::colour);
}

void bridge_service::end_session(bool refused) {
    if (m_own_id.empty()) return;
    m_kept.remove();
    m_refused_there = refused;
    forget();
    m_signing_out = true;
    const auto ended = [this, refused](bool revoked) {
        m_signing_out = false;
        if (!revoked && !refused) say(std::wstring(words::token_may_be_valid)); // REQ-SES-03
        if (const auto next = std::exchange(m_after_sign_out, {}); next.start) next.start();
    };
    const auto number = m_bridge.ask({{"ask", "signOut"}}, [this, ended](int32_t status, std::string_view text, auto) {
        const bool revoked = status == segno_ok && json::parse(text).value("revoked", false);
        later([ended, revoked] { ended(revoked); });
    });
    if (!number) later([ended] { ended(true); });
}

void bridge_service::sign_in(std::wstring address, std::wstring user, std::wstring password, life l,
                             std::function<void(sign_in_fault)> then) {
    cancel_sign_in();
    const auto fails = [this, l, then](sign_in_fault fault) {
        later([l, then, fault] {
            if (const auto held = l.lock()) then(fault);
        });
    };
    if (!m_own_id.empty()) return fails(sign_in_fault::other);
    const json request{{"ask", "signIn"}, {"address", utf8(address)}, {"user", utf8(user)}, {"password", utf8(password)}};
    const uint64_t session = ++m_session;
    const auto number = m_bridge.ask(request, [this, session, fails, l, then](int32_t status, std::string_view text, auto) {
        if (status != segno_ok) {
            return later([this, session, fails, status] {
                if (session == m_session) fails(fault_of(status));
            });
        }
        later([this, session, l, then, text = std::string(text)] {
            if (session != m_session) return revoke(text); // given up meanwhile
            const auto begin = [this, l, then, text] {
                if (!m_kept.write(text)) say(std::wstring(words::sign_in_not_kept)); // REQ-SES-02
                start(json::parse(text));
                if (const auto held = l.lock()) then(sign_in_fault::none);
            };
            if (m_signing_out) m_after_sign_out = {text, begin};
            else begin();
        });
    });
    if (!number) fails(sign_in_fault::other);
}

// The request goes on: Segno may have made the token already, and only its answer lets us take that back.
void bridge_service::cancel_sign_in() {
    if (!m_own_id.empty()) return;
    ++m_session;
    if (const auto given_up = std::exchange(m_after_sign_out, {}); given_up.start) revoke(given_up.sign_in);
}

void bridge_service::revoke(const std::string& sign_in) {
    const json all = json::parse(sign_in);
    m_bridge.ask({{"ask", "revoke"}, {"address", all.value("address", "")}, {"token", all.value("token", "")}},
                 [](int32_t, std::string_view, auto) {});
}
void bridge_service::sign_out() { end_session(false); }
void bridge_service::try_again() { m_bridge.press({{"press", "tryAgain"}}); }
void bridge_service::main_menu(int x, int y) {
    const bool is_in = !m_own_id.empty();
    m_host.main_menu(x, y, is_in ? words::sign_out(m_account) : std::wstring(), [this] { later([this] { sign_out(); }); });
}
void bridge_service::woke() { m_bridge.press({{"press", "woke"}}); }
void bridge_service::sleeps() { m_bridge.press({{"press", "pauseHere"}}); }

// ---- The library

template <class T>
void bridge_service::ask(const json& request, T (*read)(std::string_view), std::function<void(answer<T>, size_t)> then) {
    const auto brings = [this, session = m_session, then](answer<T> a, size_t mark) {
        later([this, session, then, a = std::move(a), mark]() mutable {
            if (session == m_session) then(std::move(a), mark);
        });
    };
    const auto number = m_bridge.ask(request, [this, read, brings](int32_t status, std::string_view text, auto) {
        answer<T> a;
        a.gone = status == segno_gone;
        try {
            if (status == segno_ok) a.value = read(text);
        } catch (const std::exception&) {
            m_host.problem("an answer of Segno Core was not understood");
        }
        brings(std::move(a), std::hash<std::string_view>{}(text));
    });
    if (!number) brings({}, 0);
}

template <class T>
void bridge_service::page(const json& request, T (*read)(std::string_view), life l, done<T> then) {
    ask<T>(request, read, [l = std::move(l), then = std::move(then)](answer<T> a, size_t) {
        if (const auto held = l.lock()) then(std::move(a));
    });
}

template <class T>
void bridge_service::list(const json& whole, const json& beginning, T (*read)(std::string_view), life l, done<T> then) {
    struct so_far {
        bool given = false, whole = false;
        size_t mark = 0;
    };
    const auto state = std::make_shared<so_far>();
    const auto give = [state, l, then](answer<T> a, size_t mark) {
        state->given = true;
        state->mark = mark;
        if (const auto held = l.lock()) then(std::move(a));
    };
    const std::string key = whole.dump();
    auto& known = std::get<known_lists<T>>(m_known);
    if (const auto found = known.find(key); found != known.end()) {
        later([give, k = found->second] { give({*k.value}, k.mark); });
    } else if (!beginning.is_null()) {
        ask<T>(beginning, read, [state, give](answer<T> a, size_t mark) {
            if (a.value && !state->whole) give(std::move(a), mark);
        });
    }
    ask<T>(whole, read, [this, state, give, key](answer<T> a, size_t mark) {
        state->whole = true;
        using remembered = segno::bridge_service::known<T>;
        if (a.value) std::get<known_lists<T>>(m_known).insert_or_assign(key, remembered{mark, std::make_shared<const T>(*a.value)});
        if (a.value ? !state->given || state->mark != mark : !state->given) give(std::move(a), mark);
    });
}

void bridge_service::albums(album_order order, life l, done<album_list> then) {
    const json whole{{"ask", "albums"}, {"order", name_of(order)}}, beginning{{"ask", "albumsStart"}, {"order", name_of(order)}};
    list<album_list>(whole, beginning, read_albums, std::move(l), std::move(then));
}
void bridge_service::shelf(album_order order, int count, life l, done<album_list> then) {
    const json what{{"ask", "firstAlbums"}, {"order", name_of(order)}, {"count", count}};
    list<album_list>(what, nullptr, read_albums, std::move(l), std::move(then));
}
void bridge_service::artists(life l, done<std::vector<segno::artist>> then) {
    list<std::vector<segno::artist>>({{"ask", "artists"}}, {{"ask", "artistsStart"}}, read_artists, std::move(l), std::move(then));
}
void bridge_service::playlists(life l, done<std::vector<playlist>> then) {
    list<std::vector<playlist>>({{"ask", "playlists"}}, nullptr, read_playlists, std::move(l), std::move(then));
}
void bridge_service::album(std::string id, life l, done<album_page> then) {
    page<album_page>({{"ask", "album"}, {"id", id}}, read_album, std::move(l), std::move(then));
}
void bridge_service::artist(std::string id, life l, done<artist_page> then) {
    page<artist_page>({{"ask", "artist"}, {"id", id}}, read_artist, std::move(l), std::move(then));
}
void bridge_service::search(std::wstring text, life l, done<search_results> then) {
    page<search_results>({{"ask", "search"}, {"text", utf8(text)}}, read_search, std::move(l), std::move(then));
}

void bridge_service::cover(const cover_id& id, int side, life l, done<std::vector<uint32_t>> then) {
    if (!id.id.empty() && side > 0) return m_covers.find(id, side, std::move(l), std::move(then));
    later([l = std::move(l), then = std::move(then)] {
        if (const auto held = l.lock()) then({std::nullopt, true});
    });
}

void bridge_service::waveform(std::string, life l, done<std::vector<float>> then) {
    // Segno Core passes on no waveforms yet (requirements, section 6). When it does, this is a page() like the others.
    later([l = std::move(l), then = std::move(then)] {
        if (const auto held = l.lock()) then({std::nullopt, true});
    });
}

// ---- What the user does

void bridge_service::press(button b) {
    static constexpr const char* names[] = {"play", "pause", "next", "previous"};
    if (b != button::pause) m_player.pressed_here();
    m_bridge.press({{"press", names[static_cast<int>(b)]}});
}
void bridge_service::play_here() {
    m_player.pressed_here();
    m_bridge.press({{"press", "playHere"}});
}
void bridge_service::seek(int64_t ms) { m_bridge.press({{"press", "seek"}, {"ms", std::max<int64_t>(ms, 0)}}); }

void bridge_service::jump(size_t index) {
    if (index >= m_live.entries.size()) return;
    m_player.pressed_here();
    m_bridge.press({{"press", "jump"}, {"index", index}, {"songId", m_live.entries[index].song_id}});
}

void bridge_service::play(music m, size_t index, int64_t ms) {
    m_player.pressed_here();
    const json what = std::visit(overloaded{
                                     [](const album_id& a) { return json{{"album", a.id}}; },
                                     [](const playlist_id& p) { return json{{"playlist", p.id}}; },
                                     [](const song_ids& s) { return json{{"songs", {{"ids", s.ids}}}}; },
                                 },
                                 m);
    m_bridge.press({{"press", "load"}, {"what", what}, {"index", index}, {"ms", std::max<int64_t>(ms, 0)}});
}

void bridge_service::with_songs(music m, std::function<void(std::vector<std::string>)> then) {
    if (auto* songs = std::get_if<song_ids>(&m)) return then(std::move(songs->ids));
    const auto* album = std::get_if<album_id>(&m);
    const json request{{"ask", album ? "album" : "playlist"}, {"id", album ? album->id : std::get<playlist_id>(m).id}};
    ask<std::vector<std::string>>(request, read_song_ids, [this, then = std::move(then)](answer<std::vector<std::string>> a, size_t) {
        if (a.value) then(std::move(*a.value));
        else say(std::wstring(a.gone ? words::gone : words::no_answer));
    });
}

void bridge_service::play_next(music m) {
    with_songs(std::move(m), [this](std::vector<std::string> ids) { m_bridge.press({{"press", "playNext"}, {"songs", {{"ids", ids}}}}); });
}
void bridge_service::append(music m) {
    with_songs(std::move(m), [this](std::vector<std::string> ids) { m_bridge.press({{"press", "append"}, {"songs", {{"ids", ids}}}}); });
}
void bridge_service::insert(music m, size_t at) {
    // The neighbours of now: the list may be another one when the songs of an album are known.
    const auto& rows = m_live.entries;
    at = std::min(at, rows.size());
    const auto song_at = [&](size_t row) { return row < rows.size() ? json(rows[row].song_id) : json(); }; // also for the row before 0
    json press{{"press", "insert"}, {"at", at}, {"before", song_at(at - 1)}, {"after", song_at(at)}};
    with_songs(std::move(m), [this, press](std::vector<std::string> ids) mutable {
        press["songs"] = {{"ids", ids}};
        m_bridge.press(press);
    });
}

std::pair<json, json> bridge_service::rows_and_songs(std::vector<size_t>& rows) const {
    std::ranges::sort(rows);
    rows.erase(std::ranges::unique(rows).begin(), rows.end());
    std::erase_if(rows, [&](size_t row) { return row >= m_live.entries.size(); });
    json songs = json::array();
    for (const size_t row : rows) songs.push_back(m_live.entries[row].song_id);
    return {rows, songs};
}
void bridge_service::remove(std::vector<size_t> rows) {
    const auto [indices, songs] = rows_and_songs(rows);
    if (!rows.empty()) m_bridge.press({{"press", "remove"}, {"indices", indices}, {"songIds", songs}});
}
void bridge_service::move(std::vector<size_t> rows, size_t to) {
    const auto [indices, songs] = rows_and_songs(rows);
    if (!rows.empty()) m_bridge.press({{"press", "move"}, {"indices", indices}, {"songIds", songs}, {"to", to}});
}

void bridge_service::shuffle(bool on) { m_bridge.press({{"press", "shuffle"}, {"on", on}}); }
void bridge_service::repeat(enum live::repeat mode) {
    m_bridge.press({{"press", "repeat"}, {"mode", mode == live::repeat::all ? "all" : mode == live::repeat::one ? "one" : "off"}});
}
void bridge_service::play_on(std::string device_id) {
    if (device_id == m_own_id) m_player.pressed_here();
    m_bridge.press({{"press", "transfer"}, {"deviceId", device_id}});
}
void bridge_service::rate(std::string album_id, int rating, int was) {
    m_bridge.press({{"press", "rate"}, {"albumId", album_id}, {"rating", rating}, {"was", was}});
}

void bridge_service::showing(const cover_id& cover, std::optional<accent> a) {
    json palette;
    if (a) palette = {{"raw", a->raw}, {"text", a->text}, {"onAccent", a->on_accent}, {"backdrop", a->backdrop}, {"strength", a->strength}};
    m_bridge.press({{"press", "showing"}, {"page", {{"own", {{"cover", to_json(cover)}, {"palette", palette}}}}}});
}
void bridge_service::showing_playing() { m_bridge.press({{"press", "showing"}, {"page", "playing"}}); }
void bridge_service::showing_loading() { m_bridge.press({{"press", "showing"}, {"page", "loading"}}); }

} // namespace segno
