#include "segno/updates.h"

#include "segno/text.h"
#include "segno/words.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>

namespace segno {
namespace {

using nlohmann::json;

// A member that Segno has nothing for is null.
const json& at(const json& j, const char* key) { return j.at(key); }
bool has(const json& j, const char* key) {
    const auto found = j.find(key);
    return found != j.end() && !found->is_null();
}
template <class T>
T value(const json& j, const char* key, T without = {}) {
    return has(j, key) ? j[key].get<T>() : without;
}
std::string id(const json& j, const char* key) { return value<std::string>(j, key); }
std::wstring text(const json& j, const char* key) { return wide(id(j, key)); }

template <class T>
std::vector<T> all(const json& j, T (*read)(const json&)) {
    std::vector<T> out;
    out.reserve(j.size());
    for (const auto& one : j) out.push_back(read(one));
    return out;
}

cover_id to_cover(const json& j) { return {at(j, "id"), value(j, "generated", false)}; }
cover_id cover(const json& j) { return has(j, "cover") ? to_cover(j["cover"]) : cover_id{}; }

rgb to_rgb(const std::string& hex) {
    auto digit = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        throw std::invalid_argument("not a colour");
    };
    if (hex.size() != 7 || hex[0] != '#') throw std::invalid_argument("not a colour");
    auto byte = [&](size_t at) { return static_cast<uint8_t>((digit(hex[at]) << 4) | digit(hex[at + 1])); };
    return {byte(1), byte(3), byte(5)};
}

window_colors to_window_colors(const json& j) {
    return {id(j, "scheme") == "light", to_rgb(at(j, "ground")), to_rgb(at(j, "ink")), to_rgb(at(j, "accent"))};
}

std::optional<window_colors> colors_of(const json& j) {
    if (!has(j, "windowColors")) return std::nullopt;
    try {
        return to_window_colors(j["windowColors"]);
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

// "2026-12-22T04:00:00.123Z" as milliseconds since 1970. Nothing shows less than a second.
int64_t time(const json& j, const char* key) {
    int year;
    unsigned month, day, hours, minutes, seconds;
    if (sscanf_s(id(j, key).c_str(), "%d-%u-%uT%u:%u:%u", &year, &month, &day, &hours, &minutes, &seconds) != 6) return 0;
    const std::chrono::sys_days date = std::chrono::year(year) / static_cast<int>(month) / static_cast<int>(day);
    return (date.time_since_epoch() / std::chrono::seconds(1) + hours * 3600 + minutes * 60 + seconds) * 1000;
}
int year_of(const json& j, const char* date) { return has(j, date) ? value(j[date], "year", 0) : 0; }

credit to_credit(const json& j) {
    credit out;
    if (has(j, "credit"))
        for (const auto& part : j["credit"]) out.push_back({text(part, "text"), id(part, "artistId")});
    return out;
}

std::vector<std::wstring> genres(const json& j) {
    std::vector<std::wstring> out;
    if (has(j, "genres"))
        for (const auto& genre : j["genres"]) out.push_back(wide(genre.get<std::string>()));
    return out;
}

progress to_progress(const std::string& name) {
    if (name == "playing") return progress::playing;
    if (name == "unfinished") return progress::unfinished;
    if (name == "finished") return progress::finished;
    return progress::other;
}

device_kind to_device_kind(const json& j) {
    const std::string kind = id(j, "kind");
    if (kind == "phone") return device_kind::phone;
    if (kind == "tablet") return device_kind::tablet;
    if (kind == "laptop") return device_kind::laptop;
    if (kind == "desktop") return device_kind::desktop;
    if (kind == "car") return device_kind::car;
    if (kind == "web") return device_kind::web;
    return device_kind::other;
}

album to_album(const json& j) {
    album a;
    a.id = at(j, "id");
    a.name = text(j, "name");
    a.artist_name = text(j, "artistName");
    a.by = to_credit(j);
    a.year = value(j, "year", 0);
    a.original_year = year_of(j, "originalReleaseDate");
    a.song_count = value(j, "songCount", 0);
    a.duration = value<int64_t>(j, "durationMs");
    a.cover = cover(j);
    a.colors = colors_of(j);
    a.rating = value(j, "userRating", 0);
    a.progress = to_progress(id(j, "progress"));
    if (has(j, "resume")) {
        const auto& r = j["resume"];
        a.resume = {.index = value(r, "index", 0), .ms = value<int64_t>(r, "positionMs"), .when = time(r, "updatedAt")};
        if (has(r, "updatedBy")) {
            const auto& by = r["updatedBy"];
            if (has(by, "kind")) a.resume->by = to_device_kind(by);
            a.resume->device_id = id(by, "deviceId");
            a.resume->device = text(by, "deviceName");
        }
        // As the desktop apps: by songs, and the part of the one it stands in.
        const auto length = value<int64_t>(r, "songDurationMs");
        const float song = length > 0 ? std::clamp(static_cast<float>(a.resume->ms) / static_cast<float>(length), 0.f, 1.f) : 0.f;
        const float songs = static_cast<float>(a.song_count);
        if (songs > 0) a.heard = std::clamp((static_cast<float>(a.resume->index) + song) / songs, 0.f, 1.f);
    }
    a.genres = genres(j);
    a.label = text(j, "recordLabel");
    a.catalogue = text(j, "catalogNumber");
    if (has(j, "edition")) a.edition = text(j["edition"], "title");
    a.media = text(j, "media");
    a.format = text(j, "audioFormat");
    a.play_count = value(j, "playCount", 0);
    a.created = time(j, "createdAt");
    a.last_heard = time(j, "lastListenedAt");
    if (has(j, "discs"))
        for (const auto& disc : j["discs"]) a.discs.push_back({value(disc, "disc", 0), text(disc, "title")});
    return a;
}

song to_song(const json& j) {
    song s;
    s.id = at(j, "id");
    s.album_id = id(j, "albumId");
    s.title = text(j, "title");
    s.album_name = text(j, "albumName");
    s.artist_name = text(j, "artistName");
    s.album_artist = text(j, "albumArtistName");
    s.by = to_credit(j);
    s.track = value(j, "track", 0);
    s.disc = value(j, "disc", 0);
    s.year = value(j, "year", 0);
    s.duration = value<int64_t>(j, "durationMs");
    s.cover = cover(j);
    return s;
}

artist to_artist(const json& j) {
    artist a{at(j, "id"), text(j, "name"), text(j, "letter"), value(j, "albumCount", 0), cover(j)};
    a.colors = colors_of(j);
    a.genres = genres(j);
    a.song_count = value(j, "songCount", 0);
    a.play_count = value(j, "playCount", 0);
    a.last_played = time(j, "lastPlayedAt");
    a.mean_rating = value(j, "meanRating", 0.);
    return a;
}

// Whatever a later Segno calls something else is an album.
release to_release(const std::string& word) {
    constexpr const char* words[] = {"albums", "eps", "singles", "live", "compilations", "soundtracks", "remixes", "demos", "bootlegs", "interviews", "appearsOn"};
    const auto found = std::ranges::find(words, word);
    return found == std::end(words) ? release::albums : static_cast<release>(found - std::begin(words));
}

playlist to_playlist(const json& j) {
    playlist p;
    p.id = at(j, "id");
    p.name = text(j, "name");
    if (has(j, "owner")) p.owner = text(j["owner"], "name");
    p.comment = text(j, "comment");
    p.song_count = value(j, "songCount", 0);
    p.duration = value<int64_t>(j, "durationMs");
    p.cover = cover(j);
    p.colors = colors_of(j);
    if (has(j, "mosaic")) p.mosaic = all(j["mosaic"], to_cover);
    p.read_only = at(j, "readOnly");
    p.version = value<int64_t>(j, "version");
    return p;
}

dj to_dj(const json& j) {
    const std::string icon = id(j, "icon");
    return {at(j, "id"), text(j, "name"), value(j, "albumCount", 0) ? text(j, "summary") : std::wstring(words::nothing_to_play_yet),
            icon == "heart"     ? dj::sign::heart
            : icon == "bolt"    ? dj::sign::bolt
            : icon == "sparkle" ? dj::sign::sparkle
            : icon == "leaf"    ? dj::sign::leaf
                                : dj::sign::waves};
}

earlier_queue to_earlier(const json& j) {
    earlier_queue q;
    q.id = at(j, "id");
    q.title = text(j, "title");
    q.played_at = time(j, "playedAt");
    if (has(j, "playedBy")) {
        if (has(j["playedBy"], "kind")) q.played_by = to_device_kind(j["playedBy"]);
        q.device = text(j["playedBy"], "deviceName");
    }
    for (const auto& a : at(j, "albums")) q.albums.push_back({text(a, "title"), cover(a), value(a, "songCount", 0)});
    q.resume = at(j, "resume");
    q.done = at(j, "done");
    q.finished = at(j, "finished");
    q.shown_from = at(j, "shownFrom");
    q.shown_to = at(j, "shownTo");
    return q;
}

queues_update to_queues(const json& queues) {
    queues_update u;
    for (const auto& q : queues) {
        u.queues.push_back(to_earlier(q));
        u.played_by.push_back(has(q, "playedBy") ? id(q["playedBy"], "deviceId") : std::string());
    }
    return u;
}

notice_update to_notice(const json& j) {
    const std::string what = id(j, "notice"), reason = id(j, "reason");
    const auto about = text(j, "about");
    const bool changed = what == "queueChanged" || (what == "refused" && reason == "queueChanged");
    const bool silent = what == "noAnswer" || (what == "notAdded" && reason == "noAnswer");
    return {words::notice(what, about, reason), changed ? outcome::changed : silent ? outcome::no_answer : outcome::refused,
            what == "disliked" ? id(j, "about") : std::string()};
}

heading to_heading(const json& j) {
    const std::string kind = at(j, "kind");
    const auto words = [&]() -> std::wstring {
        if (kind == "letter") return text(j, "letter");
        if (kind == "year") return has(j, "year") ? std::to_wstring(j["year"].get<int>()) : L"Undated";
        if (kind == "today") return L"Today";
        if (kind == "yesterday") return L"Yesterday";
        if (kind == "thisWeek") return L"This Week";
        if (kind == "earlierInMonth") return words::earlier_in(at(j, "month"));
        if (kind == "month") return words::month(at(j, "month"));
        return L"Unknown Date";
    };
    return {at(j, "start"), words()};
}

running_place to_place(const json& j) {
    return {at(j, "ms"), value<int64_t>(j, "durationMs"), at(j, "running"), running_place::clock::now()};
}

live_update to_live(const json& j) {
    live_update u;
    live& l = u.live;
    if (has(j, "queue")) {
        const auto& q = j["queue"];
        l.queue_id = at(q, "id");
        l.name = text(q, "name");
        l.playlist_id = id(q, "playlistId");
        if (has(q, "station")) l.dj = live::playing_dj{q["station"], {}};
        const auto &items = at(q, "items"), &albums = at(q, "albumIds");
        l.entries.reserve(items.size());
        for (size_t i = 0; i < items.size(); ++i)
            l.entries.push_back({items[i], i < albums.size() && !albums[i].is_null() ? albums[i].get<std::string>() : std::string()});
        l.current = value(q, "currentIndex", -1);
        const std::string state = at(q, "state"), repeat = at(q, "repeat");
        l.state = state == "playing" ? live::state::playing : state == "paused" ? live::state::paused : live::state::stopped;
        l.repeat = repeat == "all" ? live::repeat::all : repeat == "one" ? live::repeat::one : live::repeat::off;
        l.shuffle = at(q, "shuffle");
        if (has(j, "activePlayer")) {
            u.holder_id = at(j["activePlayer"], "deviceId");
            u.holder_name = text(j["activePlayer"], "deviceName");
        } else if (has(q, "lease")) {
            u.holder_id = at(q["lease"], "deviceId");
            u.holder_name = text(q["lease"], "deviceName");
        }
        if (has(q, "now")) {
            const auto& n = q["now"];
            l.now = live::playing{at(n, "songId"),
                                  id(n, "albumId"),
                                  id(n, "artistId"),
                                  text(n, "title"),
                                  text(n, "artistName"),
                                  text(n, "albumName"),
                                  value(n, "year", 0),
                                  cover(n),
                                  value(n, "albumRating", 0),
                                  value<int64_t>(n, "durationMs")};
        }
    }
    l.can_go_next = value(j, "canGoNext", false);
    l.can_go_back = value(j, "canGoBack", false);
    for (const auto& device : at(j, "playOn"))
        l.devices.push_back({at(device, "deviceId"), text(device, "deviceName"), text(device, "appName"), value(device, "isHolder", false),
                             to_device_kind(device)});
    l.moving_to = id(j, "movingTo");
    if (has(j, "lost")) l.lost = live::lost_device{text(j["lost"], "deviceName"), to_device_kind(j["lost"])};

    if (has(j, "place")) u.place = to_place(j["place"]);
    if (has(j, "here")) {
        const auto& h = j["here"];
        u.here = live_update::own{value(h, "index", -1), at(h, "songId"), at(h, "playing"), to_place(h)};
    }
    return u;
}

connection to_connection(const std::string& state) {
    if (state == "online") return connection::online;
    if (state == "reconnecting") return connection::reconnecting;
    if (state == "noAnswer") return connection::no_answer;
    if (state == "serverError" || state == "wrongVersion") return connection::server_error; // "versions" has said more
    if (state == "signedOut") return connection::signed_out;
    return connection::connecting;
}

std::optional<cue> to_cue(const json& j, const char* key) {
    if (!has(j, key)) return std::nullopt;
    const auto& c = j[key];
    return cue{at(c, "start"), id(c, "songId"), id(c, "suffix"), value(c, "gainDb", 0.0)};
}

} // namespace

update read_update(std::string_view text) {
    const json j = json::parse(text);
    const std::string type = at(j, "type");
    if (type == "connection") return to_connection(at(j, "state"));
    if (type == "live") return to_live(j);
    if (type == "songs") return songs_update{all(at(j, "songs"), to_song), at(j, "missing").get<std::vector<std::string>>()};
    if (type == "rated") return rated_update{at(j, "albumId"), at(j, "rating")};
    if (type == "readPageAgain") return library_changed{};
    if (type == "versions") return notice_update{words::versions(id(j, "versions"))};
    if (type == "notice") return to_notice(j);
    if (type == "pressed") return pressed_update{at(j, "press"), at(j, "outcome") == "done"};
    if (type == "queues") return to_queues(at(j, "queues"));
    return nothing_new{};
}

album_list read_albums(std::string_view text) {
    const json j = json::parse(text);
    return {all(at(j, "albums"), to_album), all(at(j, "headings"), to_heading)};
}

std::vector<artist> read_artists(std::string_view text) { return all(json::parse(text), to_artist); }
std::vector<playlist> read_playlists(std::string_view text) { return all(json::parse(text), to_playlist); }

album_page read_album(std::string_view text) {
    const json j = json::parse(text);
    return {to_album(at(j, "album")), all(at(j, "songs"), to_song)};
}

artist_page read_artist(std::string_view text) {
    const json j = json::parse(text);
    artist_page page{to_artist(at(j, "artist")), all(at(j, "albums"), to_album), {}};
    for (const auto& word : at(j, "sections")) page.sections.push_back(to_release(word));
    page.sections.resize(page.albums.size());
    return page;
}

playlist_page read_playlist(std::string_view text) {
    const json j = json::parse(text);
    return {to_playlist(at(j, "playlist")), all(at(j, "songs"), to_song)};
}

std::vector<dj> read_djs(std::string_view text) { return all(json::parse(text), to_dj); }

search_results read_search(std::string_view text) {
    const json j = json::parse(text);
    search_results r{all(at(j, "artists"), to_artist), all(at(j, "albums"), to_album), all(at(j, "songs"), to_song)};
    const auto& total = at(j, "total");
    r.artists_total = at(total, "artists");
    r.albums_total = at(total, "albums");
    r.songs_total = at(total, "songs");
    const std::string best = id(j, "best");
    if (best == "artists") r.best = result_kind::artists;
    else if (best == "albums") r.best = result_kind::albums;
    else if (best == "songs") r.best = result_kind::songs;
    return r;
}

outcome read_deletion(std::string_view text) { return at(json::parse(text), "deleted") ? outcome::done : outcome::changed; }

std::vector<float> read_waveform(std::string_view text) { return json::parse(text).get<std::vector<float>>(); }

window_colors read_window_colors(std::string_view text) { return to_window_colors(json::parse(text)); }

player_command read_command(std::string_view text) {
    const json j = json::parse(text);
    const std::string what = at(j, "do");
    player_command c;
    using enum player_command::does;
    c.what = what == "load"      ? load
             : what == "next"    ? next
             : what == "seek"    ? seek
             : what == "stop"    ? stop
             : what == "fadeOut" ? fade_out
                                 : nothing;
    c.current = to_cue(j, "current");
    c.next = to_cue(j, "next");
    c.ms = value<int64_t>(j, "ms");
    c.fades_in = value(j, "fadesIn", false);
    const std::string why = id(j, "why");
    c.wanted_here = why == "pressed" || why == "playOn";
    if (c.what == load && !c.current) throw std::invalid_argument("load without a song");
    return c;
}

} // namespace segno
