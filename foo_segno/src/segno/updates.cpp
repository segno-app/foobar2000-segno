#include "segno/updates.h"

#include "segno/text.h"
#include "segno/words.h"

#include <nlohmann/json.hpp>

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

accent to_accent(const json& j) {
    return {at(j, "raw"), at(j, "text"), at(j, "onAccent"), at(j, "backdrop"), at(j, "strength")};
}

credit to_credit(const json& j) {
    credit out;
    if (has(j, "credit"))
        for (const auto& part : j["credit"]) out.push_back({text(part, "text"), id(part, "artistId")});
    return out;
}

progress to_progress(const std::string& name) {
    if (name == "playing") return progress::playing;
    if (name == "unfinished") return progress::unfinished;
    if (name == "finished") return progress::finished;
    return progress::other;
}

album to_album(const json& j) {
    album a;
    a.id = at(j, "id");
    a.name = text(j, "name");
    a.artist_name = text(j, "artistName");
    a.by = to_credit(j);
    a.year = value(j, "year", 0);
    a.original_year = value(j, "originalYear", 0);
    a.song_count = value(j, "songCount", 0);
    a.duration = value<int64_t>(j, "durationMs");
    a.cover = cover(j);
    if (has(j, "accent")) a.accent = to_accent(j["accent"]);
    a.rating = value(j, "rating", 0);
    a.progress = to_progress(id(j, "progress"));
    if (has(j, "resume")) {
        const auto& r = j["resume"];
        a.resume = {value(r, "index", 0), value<int64_t>(r, "ms"), has(r, "by") ? text(r["by"], "deviceName") : L""};
        // As the desktop apps: by songs, and the part of the one it stands in.
        const auto length = value<int64_t>(r, "songDurationMs");
        const float song = length > 0 ? std::clamp(static_cast<float>(a.resume->ms) / static_cast<float>(length), 0.f, 1.f) : 0.f;
        const float songs = static_cast<float>(a.song_count);
        if (songs > 0) a.heard = std::clamp((static_cast<float>(a.resume->index) + song) / songs, 0.f, 1.f);
    }
    if (has(j, "genres"))
        for (const auto& genre : j["genres"]) a.genres.push_back(wide(genre.get<std::string>()));
    a.label = text(j, "recordLabel");
    a.catalogue = text(j, "catalogNumber");
    a.edition = text(j, "editionTitle");
    a.media = text(j, "media");
    a.format = text(j, "audioFormat");
    a.play_count = value(j, "playCount", 0);
    a.created = value<int64_t>(j, "createdAt");
    a.last_heard = value<int64_t>(j, "lastListenedAt");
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

queue_song to_queue_song(const json& j) { return {to_song(j), id(j, "suffix")}; }

artist to_artist(const json& j) {
    return {at(j, "id"), text(j, "name"), text(j, "letter"), value(j, "albumCount", 0), cover(j)};
}

playlist to_playlist(const json& j) {
    playlist p;
    p.id = at(j, "id");
    p.name = text(j, "name");
    if (has(j, "owner")) p.owner = text(j["owner"], "name");
    p.song_count = value(j, "songCount", 0);
    p.duration = value<int64_t>(j, "durationMs");
    p.cover = cover(j);
    if (has(j, "mosaic")) p.mosaic = all(j["mosaic"], to_cover);
    return p;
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
        const auto &items = at(q, "items"), &albums = at(q, "albumIds");
        l.entries.reserve(items.size());
        for (size_t i = 0; i < items.size(); ++i)
            l.entries.push_back({items[i], i < albums.size() && !albums[i].is_null() ? albums[i].get<std::string>() : std::string()});
        l.current = value(q, "currentIndex", -1);
        const std::string state = at(q, "state"), repeat = at(q, "repeat");
        l.state = state == "playing" ? live::state::playing : state == "paused" ? live::state::paused : live::state::stopped;
        l.repeat = repeat == "all" ? live::repeat::all : repeat == "one" ? live::repeat::one : live::repeat::off;
        l.shuffle = at(q, "shuffle");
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
        l.devices.push_back({at(device, "id"), text(device, "name"), text(device, "appName"), value(device, "isHolder", false)});
    if (has(j, "holder")) {
        u.holder_id = at(j["holder"], "id");
        u.holder_name = text(j["holder"], "name");
    }
    if (has(j, "place")) u.place = to_place(j["place"]);
    if (has(j, "here")) {
        const auto& h = j["here"];
        u.here = live_update::own{at(h, "index"), at(h, "songId"), at(h, "playing"), to_place(h)};
    }
    return u;
}

connection to_connection(const std::string& state) {
    if (state == "online") return connection::online;
    if (state == "reconnecting") return connection::reconnecting;
    if (state == "noAnswer") return connection::no_answer;
    if (state == "serverError") return connection::server_error;
    if (state == "signedOut") return connection::signed_out;
    return connection::connecting;
}

std::optional<cue> to_cue(const json& j, const char* key) {
    if (!has(j, key)) return std::nullopt;
    const auto& c = j[key];
    return cue{at(c, "start"), id(c, "songId"), value(c, "isFlac", false), value(c, "gainDb", 0.0)};
}

} // namespace

update read_update(std::string_view text) {
    const json j = json::parse(text);
    const std::string type = at(j, "type");
    if (type == "connection") return to_connection(at(j, "state"));
    if (type == "live") return to_live(j);
    if (type == "songs") return songs_update{all(at(j, "songs"), to_queue_song), at(j, "missing").get<std::vector<std::string>>()};
    if (type == "colour") return to_accent(at(j, "palette"));
    if (type == "rated") return rated_update{at(j, "albumId"), at(j, "rating")};
    if (type == "readPageAgain") return library_changed{};
    if (type == "notice") {
        const std::string notice = at(j, "notice");
        return notice_update{words::notice(notice, segno::text(j, "about"), id(j, "reason")), notice == "noOutput"};
    }
    return nothing_new{};
}

album_list read_albums(std::string_view text) {
    const json j = json::parse(text);
    return {all(at(j, "albums"), to_album), all(at(j, "headings"), to_heading)};
}

std::vector<artist> read_artists(std::string_view text) { return all(at(json::parse(text), "artists"), to_artist); }
std::vector<playlist> read_playlists(std::string_view text) { return all(json::parse(text), to_playlist); }

album_page read_album(std::string_view text) {
    const json j = json::parse(text);
    return {to_album(at(j, "album")), all(at(j, "songs"), to_song)};
}

artist_page read_artist(std::string_view text) {
    const json j = json::parse(text);
    return {to_artist(at(j, "artist")), all(at(j, "albums"), to_album)};
}

std::vector<std::string> read_song_ids(std::string_view text) {
    std::vector<std::string> ids;
    const json j = json::parse(text);
    for (const auto& song : at(j, "songs")) ids.push_back(at(song, "id"));
    return ids;
}

search_results read_search(std::string_view text) {
    const json j = json::parse(text);
    return {all(at(j, "artists"), to_artist), all(at(j, "albums"), to_album), all(at(j, "songs"), to_song)};
}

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
    if (c.what == load && !c.current) throw std::invalid_argument("load without a song");
    return c;
}

} // namespace segno
