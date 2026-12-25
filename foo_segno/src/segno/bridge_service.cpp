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
    case segno_app_too_old: return sign_in_fault::app_too_old;
    case segno_server_too_old: return sign_in_fault::server_too_old;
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

json artist_json(const std::string& id, service::artist_order order = service::artist_order::discography, bool shuffle = false) {
    using enum service::artist_order;
    const char* const name = order == newest ? "newest" : order == best ? "best" : "discography";
    return {{"artist", {{"id", id}, {"order", name}, {"shuffle", shuffle}}}};
}

// music, and a source of more kinds
template <class Source>
json to_json(const Source& m) {
    return std::visit(overloaded{
                          [](const service::album_id& a) { return json{{"album", a.id}}; },
                          [](const service::playlist_id& p) { return json{{"playlist", p.id}}; },
                          [](const service::song_ids& s) { return json{{"ids", s.ids}}; },
                          [](const service::artist_id& a) { return artist_json(a.id); },
                      },
                      m);
}

} // namespace

bridge_service::bridge_service(host& h, sound& s, const std::optional<bridge_functions>& f, const component_facts& facts)
    : m_host(h), m_kept(facts.folder),
      m_bridge({
          .update =
              [this](std::string_view text) {
                  auto u = read_update(text);
                  // At once: a command that comes right after may need their names.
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
    ++m_session;
    tell_all_refused();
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

void bridge_service::say(std::wstring notice, std::optional<dislike> undo) {
    if (notice.empty()) return;
    m_notice = std::move(notice);
    m_undo = std::move(undo);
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
                   [this](notice_update& n) { take_notice(std::move(n)); },
                   [this](pressed_update p) {
                       const auto why = std::exchange(m_why, outcome::refused);
                       const auto one = m_told.extract(p.press);
                       if (one.empty()) return;
                       if (const auto held = one.mapped().whose.lock()) one.mapped().then(p.done ? outcome::done : why);
                   },
                   [this](queues_update& q) {
                       for (size_t i = 0; i < q.queues.size(); ++i)
                           if (q.played_by[i] == m_own_id) q.queues[i].device.clear();
                       m_earlier = std::move(q.queues);
                       tell(change::queues);
                   },
               },
               u);
}

void bridge_service::take_notice(notice_update n) {
    m_why = n.why;
    if (n.disliked.empty()) return say(std::move(n.text));
    if (m_disliking && m_disliking->what.album_id == n.disliked)
        say(words::disliked(m_disliking->album, m_disliking->dj), m_disliking->what);
}

void bridge_service::take_live(live_update u) {
    m_live = std::move(u.live);
    m_place = u.place;
    auto& l = m_live;
    for (auto& d : l.devices) {
        d.here = d.id == m_own_id;
        if (d.id == u.holder_id) l.elsewhere_kind = d.kind;
    }
    if (u.here) {
        l.current = u.here->index;
        m_place = u.here->place;
        l.state = u.here->playing ? live::state::playing : live::state::paused;
        if (!l.now || l.now->song_id != u.here->song_id) l.now = live::playing{.song_id = u.here->song_id};
    }
    l.here = u.here.has_value() || (!m_own_id.empty() && u.holder_id == m_own_id);
    if (l.here) l.elsewhere_kind = device_kind::other;
    else l.elsewhere = std::move(u.holder_name);
    if (l.current >= static_cast<int>(l.entries.size())) l.current = -1;
    join();
    name_dj();
    tell(change::live);
}

void bridge_service::name_dj() {
    auto& dj = m_live.dj;
    if (!dj) return;
    if (const auto known = m_dj_names.find(dj->id); known != m_dj_names.end()) {
        dj->name = known->second;
        return;
    }
    if (std::exchange(m_dj_asked, dj->id) == dj->id) return; // it stays unknown until somebody opens the DJs
    ask<std::vector<segno::dj>>({{"ask", "stations"}}, read_djs, [this](answer<std::vector<segno::dj>> a, size_t) {
        if (a.value) learn(*a.value);
        else m_dj_asked.clear(); // the next change asks again
    });
}

void bridge_service::learn(const std::vector<dj>& all) {
    for (const auto& one : all) m_dj_names[one.id] = one.name;
    if (!m_live.dj || !m_live.dj->name.empty()) return;
    name_dj();
    if (!m_live.dj->name.empty()) tell(change::live);
}

void bridge_service::take_songs(songs_update u) {
    m_songs.clear();
    for (auto& s : u.songs) m_songs.emplace(s.id, std::move(s));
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
    m_earlier.clear();
    m_dj_names.clear();
    m_dj_asked.clear();
    m_disliking.reset();
    m_undo.reset();
    later([this] { tell_all_refused(); });
    m_player.command({player_command::does::stop});
    tell_later(change::connection);
    tell_later(change::live);
    tell_later(change::queues);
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
    m_host.main_menu(x, y, is_in ? words::sign_out(m_account) : std::wstring(), [this] { later([this] { ask_to_sign_out(); }); });
}
void bridge_service::ask_to_sign_out() {
    if (m_own_id.empty()) return;
    // Whoever is signed in when the answer comes may be somebody else.
    m_host.ask(words::sign_out_title, words::sign_out_text, [this, session = m_session] {
        later([this, session] {
            if (session == m_session) sign_out();
        });
    });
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
void bridge_service::recent_artists(int count, life l, done<std::vector<segno::artist>> then) {
    list<std::vector<segno::artist>>({{"ask", "recentArtists"}, {"count", count}}, nullptr, read_artists, std::move(l), std::move(then));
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
void bridge_service::read_playlist(std::string id, life l, done<playlist_page> then) {
    page<playlist_page>({{"ask", "playlist"}, {"id", id}}, segno::read_playlist, std::move(l), std::move(then));
}
void bridge_service::djs(life l, done<std::vector<dj>> then) {
    const auto comes = [this, l = std::move(l), then = std::move(then)](answer<std::vector<dj>> a, size_t) {
        if (a.value) learn(*a.value);
        if (const auto held = l.lock()) then(std::move(a));
    };
    ask<std::vector<dj>>({{"ask", "stations"}}, read_djs, comes);
}
void bridge_service::search(std::wstring text, life l, done<search_results> then) {
    page<search_results>({{"ask", "search"}, {"text", utf8(text)}}, read_search, std::move(l), std::move(then));
}
void bridge_service::search_more(std::wstring text, result_kind kind, int offset, int count, life l, done<search_results> then) {
    const char* const name = kind == result_kind::artists ? "artists" : kind == result_kind::albums ? "albums" : "songs";
    page<search_results>({{"ask", "searchMore"}, {"text", utf8(text)}, {"kind", name}, {"offset", offset}, {"count", count}}, read_search,
                         std::move(l), std::move(then));
}

void bridge_service::cover(const cover_id& id, int side, life l, done<std::vector<uint32_t>> then) {
    if (!id.id.empty() && side > 0) return m_covers.find(id, side, std::move(l), std::move(then));
    later([l = std::move(l), then = std::move(then)] {
        if (const auto held = l.lock()) then({std::nullopt, true});
    });
}

void bridge_service::waveform(std::string song_id, life l, done<std::vector<float>> then) {
    page<std::vector<float>>({{"ask", "waveform"}, {"songId", song_id}}, read_waveform, std::move(l), std::move(then));
}

// ---- What the user does

void bridge_service::press(button b) {
    static constexpr const char* names[] = {"play", "pause", "next", "previous"};

    m_bridge.press({{"press", names[static_cast<int>(b)]}});
}
void bridge_service::play_here() { m_bridge.press({{"press", "playHere"}}); }
void bridge_service::seek(int64_t ms) { m_bridge.press({{"press", "seek"}, {"ms", std::max<int64_t>(ms, 0)}}); }

void bridge_service::jump_to(queue_row row) { m_bridge.press({{"press", "jump"}, {"index", row.index}, {"songId", row.song_id}}); }
void bridge_service::play(music m, size_t index, int64_t ms) {
    json what = to_json(m);
    if (what.contains("ids")) what = {{"songs", what}};
    m_bridge.press({{"press", "load"}, {"what", what}, {"index", index}, {"ms", std::max<int64_t>(ms, 0)}});
}

void bridge_service::play_next(music m) { m_bridge.press({{"press", "playNext"}, {"songs", to_json(m)}}); }
void bridge_service::append(music m) { m_bridge.press({{"press", "append"}, {"songs", to_json(m)}}); }
void bridge_service::play_artist(std::string id, artist_order order, bool shuffled) {
    m_bridge.press({{"press", "load"}, {"what", artist_json(id, order, shuffled)}, {"index", 0}}); // Segno says where it begins
}
void bridge_service::play_artist_next(std::string id) { m_bridge.press({{"press", "playNext"}, {"songs", artist_json(id)}}); }
void bridge_service::append_artist(std::string id) { m_bridge.press({{"press", "append"}, {"songs", artist_json(id)}}); }

// ---- Edits of what the user saw. Segno Core compares it with its list, and a queue that has changed there stays as it is.

void bridge_service::press(const json& what, life l, told then) {
    const uint64_t number = what.is_null() ? 0 : m_bridge.press(what);
    if (!then) return;
    if (number) m_told.insert_or_assign(number, waiting_told{std::move(l), std::move(then)}); // its "pressed" comes on a later turn
    else later([l = std::move(l), then = std::move(then)] {
        if (const auto held = l.lock()) then(outcome::refused);
    });
}

void bridge_service::tell_all_refused() {
    for (const auto& [number, one] : std::exchange(m_told, {}))
        if (const auto held = one.whose.lock()) one.then(outcome::refused);
    for (const auto& [number, then] : std::exchange(m_changes, {})) then(outcome::refused);
}

// Null without rows: then there is nothing to do.
static json edit_json(const char* name, std::vector<service::queue_row> rows) {
    if (rows.empty()) return {};
    std::ranges::sort(rows, {}, &service::queue_row::index);
    rows.erase(std::ranges::unique(rows).begin(), rows.end());
    json indices = json::array(), songs = json::array();
    for (const auto& r : rows) {
        indices.push_back(r.index);
        songs.push_back(r.song_id);
    }
    return {{"press", name}, {"indices", indices}, {"songIds", songs}};
}

void bridge_service::remove_rows(std::vector<queue_row> rows, life l, told then) {
    press(edit_json("remove", std::move(rows)), std::move(l), std::move(then));
}

void bridge_service::move_rows(std::vector<queue_row> rows, size_t to, life l, told then) {
    json what = edit_json("move", std::move(rows));
    if (!what.is_null()) what["to"] = to;
    press(what, std::move(l), std::move(then));
}

void bridge_service::insert_at(source of, queue_gap gap, life l, told then) {
    const auto beside = [](const std::string& song) { return song.empty() ? json() : json(song); };
    press({{"press", "insert"}, {"songs", to_json(of)}, {"at", gap.at}, {"before", beside(gap.before)}, {"after", beside(gap.after)}},
          std::move(l), std::move(then));
}

void bridge_service::give_up_edit() { say(words::notice("queueChanged", {}, {})); }

// ---- The whole queue, playlists and the DJs

void bridge_service::new_queue() { m_bridge.press({{"press", "new"}}); }
void bridge_service::go_on_with(std::string queue_id) { m_bridge.press({{"press", "switch"}, {"queueId", queue_id}}); }

void bridge_service::change_there(const json& request, std::function<void(outcome)> then) {
    const uint64_t change = ++m_change;
    m_changes.emplace(change, std::move(then));
    const auto comes = [this, change](outcome o) {
        later([this, change, o] {
            if (const auto one = m_changes.extract(change); !one.empty()) one.mapped()(o);
        });
    };
    const bool deletes = request["ask"] == "deletePlaylist";
    const auto number = m_bridge.ask(request, [this, comes, deletes](int32_t status, std::string_view text, auto) {
        auto o = status == segno_ok ? outcome::done : status == segno_no_answer ? outcome::no_answer : outcome::refused;
        try {
            if (deletes && status == segno_ok) o = read_deletion(text);
        } catch (const std::exception&) {
            o = outcome::refused;
            m_host.problem("an answer of Segno Core was not understood");
        }
        comes(o);
    });
    if (!number) comes(outcome::refused);
}

void bridge_service::save_queue(std::wstring name, std::string queue_id, life l, told then) {
    const auto over = [l = std::move(l), then = std::move(then)](outcome o) {
        if (const auto held = l.lock()) then(o);
    };
    change_there({{"ask", "saveQueue"}, {"name", utf8(name)}, {"queueId", queue_id}}, over);
}

void bridge_service::delete_playlist(std::string id, int64_t version, life l, told then) {
    const auto over = [this, l = std::move(l), then = std::move(then), session = m_session](outcome o) {
        if (session == m_session) {
            if (o != outcome::done) say(std::wstring(o == outcome::changed ? words::playlist_changed : words::playlist_not_deleted));
            tell_later(change::library); // also when it failed: perhaps only the answer was lost
        }
        if (const auto held = l.lock()) then(o);
    };
    change_there({{"ask", "deletePlaylist"}, {"id", id}, {"version", version}}, over);
}

void bridge_service::play_dj(std::string id) {
    m_bridge.press({{"press", "load"}, {"what", {{"station", id}}}, {"index", 0}});
}
void bridge_service::skip_album(life l, told then) { press({{"press", "skipAlbum"}}, std::move(l), std::move(then)); }
void bridge_service::dislike_album(std::string id, life l, told then) {
    const auto& now = m_live.now;
    if (m_live.dj) m_disliking = {{m_live.dj->id, id}, now && now->album_id == id ? now->album : std::wstring(), m_live.dj->name};
    press({{"press", "dislike"}, {"albumId", id}}, std::move(l), std::move(then));
}
void bridge_service::undo(dislike what) {
    const bool is_last = m_disliking && m_disliking->what.dj_id == what.dj_id && m_disliking->what.album_id == what.album_id;
    const auto names = is_last ? *m_disliking : disliked_album{what, {}, {}};
    const auto over = [this, names, session = m_session](outcome o) {
        if (session != m_session) return;
        if (o == outcome::done) say(words::may_play_again(names.album, names.dj));
        else say(std::wstring(o == outcome::no_answer ? words::no_answer : words::refused));
    };
    change_there({{"ask", "undoDislike"}, {"stationId", what.dj_id}, {"albumId", what.album_id}}, over);
}
void bridge_service::shuffle(bool on) { m_bridge.press({{"press", "shuffle"}, {"on", on}}); }
void bridge_service::repeat(enum live::repeat mode) {
    m_bridge.press({{"press", "repeat"}, {"mode", mode == live::repeat::all ? "all" : mode == live::repeat::one ? "one" : "off"}});
}
void bridge_service::play_on(std::string device_id) {

    m_bridge.press({{"press", "transfer"}, {"deviceId", device_id}});
}
void bridge_service::rate(std::string album_id, int rating, int was) {
    m_bridge.press({{"press", "rate"}, {"albumId", album_id}, {"rating", rating}, {"was", was}});
}

void bridge_service::showing(const cover_id& cover, std::optional<accent> a) {
    json palette;
    if (a)
        palette = {{"raw", colour_name(a->raw)},
                   {"text", colour_name(a->text)},
                   {"onAccent", colour_name(a->on_accent)},
                   {"backdrop", {{"color", colour_name(a->backdrop)}, {"strength", a->strength}}}};
    m_bridge.press({{"press", "showing"}, {"page", {{"own", {{"cover", to_json(cover)}, {"palette", palette}}}}}});
}
void bridge_service::showing_playing() { m_bridge.press({{"press", "showing"}, {"page", "playing"}}); }
void bridge_service::showing_loading() { m_bridge.press({{"press", "showing"}, {"page", "loading"}}); }

} // namespace segno
