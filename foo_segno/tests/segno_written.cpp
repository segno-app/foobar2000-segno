#include "segno/updates.h"
#include "test.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>

#include <windows.h>

using namespace segno;
using nlohmann::json;

// bridge/written.json is what the bridge writes, kept by its own tests. A member that is renamed on one side only fails here or there.
namespace {

json written() {
    wchar_t program[MAX_PATH]{};
    GetModuleFileNameW(nullptr, program, MAX_PATH);
    const auto repo = std::filesystem::path(program).parent_path().parent_path().parent_path(); // from out, Release or Debug
    std::ifstream file(repo / "bridge" / "written.json", std::ios::binary);
    return json::parse(file);
}

template <class T>
T update_of(const json& j) { return std::get<T>(read_update(j.dump())); }

const cover_id first{"cv_1"}, second{"cv_2"};

void check_all(const album& a) {
    CHECK(a.id == "al_1" && a.name == L"Blue" && a.artist_name == L"Ann" && a.by.at(0).text == L"Ann" && a.by[0].artist_id == "ar_1");
    CHECK(a.year == 2024 && a.original_year == 1999 && a.song_count == 4 && a.duration == 240000 && a.cover == first);
    CHECK(a.colors && !a.colors->light && a.colors->ground == (rgb{0x15, 0x22, 0x3a}) && a.colors->ink == (rgb{0xf3, 0xf4, 0xf5}) && a.colors->accent == (rgb{0x59, 0x7a, 0xb3}));
    CHECK(a.rating == 3 && a.progress == progress::unfinished && near_to(a.heard, 0.375f));
    CHECK(a.resume && a.resume->index == 1 && a.resume->ms == 30000 && a.resume->when - a.created == 3000);
    CHECK(a.resume->by == device_kind::phone && a.resume->device_id == "d-phone" && a.resume->device == L"Phone");
    CHECK(a.genres == std::vector<std::wstring>{L"Folk"} && a.label == L"Label" && a.catalogue == L"C 1" && a.edition == L"Remaster");
    CHECK(a.media == L"CD" && a.format == L"FLAC 16/44.1" && a.play_count == 6 && a.last_heard - a.created == 1000);
    CHECK(a.discs.at(0).number == 1 && a.discs[0].title == L"Side");
}
void check_all(const song& s) {
    CHECK(s.id == "so_1" && s.album_id == "al_1" && s.title == L"One" && s.album_name == L"Blue" && s.artist_name == L"Ann");
    CHECK(s.album_artist == L"Ann and Ben" && s.by.at(0).artist_id == "ar_1" && s.track == 7 && s.disc == 1 && s.year == 2024);
    CHECK(s.duration == 60000 && s.cover == first);
}
void check_all(const artist& a) {
    CHECK(a.id == "ar_1" && a.name == L"Ann" && a.letter == L"A" && a.album_count == 2 && a.cover == second);
}
void check_all(const playlist& p) {
    CHECK(p.id == "pl_1" && p.name == L"Mix" && p.owner == L"alice" && p.song_count == 9 && p.duration == 540000);
    CHECK(p.mosaic == std::vector{first} && p.comment == L"For the road" && p.read_only && p.version == 3);
}

} // namespace

TEST(what_the_bridge_writes_about_music, "every member of the bridge's albums, songs, artists and playlists arrives (REQ-BRW)") {
    json all = written();
    all.at("album").at("album").at("cover").at("generated") = true;
    CHECK(read_album(all.at("album").dump()).album.cover.generated);
    all.at("album").at("album").at("cover").at("generated") = false;
    const auto list = read_albums(all.at("firstAlbums").dump());
    check_all(list.albums.at(0));
    CHECK(list.headings.at(0).start == 0 && list.headings[0].text == L"B");
    const auto album = read_album(all.at("album").dump());
    check_all(album.album);
    check_all(album.songs.at(0));
    const auto artist = read_artist(all.at("artist").dump());
    check_all(artist.artist);
    check_all(artist.albums.at(0));
    check_all(read_artists(all.at("artists").dump()).at(0));
    check_all(read_playlists(all.at("playlists").dump()).at(0));
    const auto found = read_search(all.at("search").dump());
    check_all(found.artists.at(0));
    check_all(found.albums.at(0));
    check_all(found.songs.at(0));
    CHECK(found.artists_total == 1 && found.albums_total == 30 && found.songs_total == 40 && found.best == result_kind::songs);
    const auto list_of_songs = read_playlist(all.at("playlist").dump());
    check_all(list_of_songs.playlist);
    check_all(list_of_songs.songs.at(0));
    const auto dj = read_djs(all.at("stations").dump()).at(0);
    CHECK(dj.id == "st_1" && dj.name == L"Radio" && dj.about == L"All of it" && dj.sign == dj::sign::heart);
    const auto wc = read_window_colors(all.at("windowColors").dump());
    CHECK(!wc.light && wc.ground == (rgb{0x15, 0x22, 0x3a}) && wc.ink == (rgb{0xf3, 0xf4, 0xf5}) && wc.accent == (rgb{0x59, 0x7a, 0xb3}));
    all.at("album").at("album").at("windowColors") = {{"scheme", "dark"}, {"ground", "bad"}};
    const auto bad_colors = read_album(all.at("album").dump());
    CHECK(bad_colors.album.id == "al_1" && !bad_colors.album.colors);
    CHECK(read_deletion(all.at("deletePlaylist").dump()) == outcome::changed);
}

TEST(what_the_bridge_writes_about_the_queue, "every member of the bridge's updates and commands arrives (REQ-CON)") {
    json all = written();
    CHECK(update_of<connection>(all.at("connection")) == connection::online);
    const auto songs = update_of<songs_update>(all.at("songs"));
    check_all(songs.songs.at(0));
    CHECK((songs.missing == std::vector<std::string>{"so_2", "so_3", "so_4"}));
    const auto rated = update_of<rated_update>(all.at("rated"));
    CHECK(rated.album_id == "al_1" && rated.rating == 4);
    const auto notice = update_of<notice_update>(all.at("notice"));
    CHECK(notice.text == L"The queue changed meanwhile" && notice.why == outcome::changed && notice.disliked.empty());
    all.at("notice").at("notice") = "disliked";
    all.at("notice").at("about") = "al_1";
    CHECK(update_of<notice_update>(all.at("notice")).disliked == "al_1");
    const auto pressed = update_of<pressed_update>(all.at("pressed"));
    CHECK(pressed.press == 1 && !pressed.done);
    const auto queues = update_of<queues_update>(all.at("queues"));
    const auto& q = queues.queues.at(0);
    CHECK(q.id == "q_2" && q.title == L"Red" && q.played_at % 60000 == 3000 && q.played_by == device_kind::phone && q.device == L"Phone");
    CHECK(q.albums.size() == 2 && q.albums[0].title == L"Blue" && q.albums[0].cover == first && q.albums[0].song_count == 2);
    CHECK(q.resume == 1 && q.done == 1 && !q.finished && q.shown_from == 0 && q.shown_to == 2 && queues.played_by.at(0) == "d-phone");

    all.at("live").at("movingTo") = "d-1";
    const auto held = update_of<live_update>(all.at("live"));
    const live& l = held.live;
    CHECK(l.queue_id == "q_1" && l.name == L"Mine" && l.entries.size() == 4 && l.entries[3].song_id == "so_4" && l.entries[3].album_id == "al_2");
    CHECK(l.current == 0 && l.state == live::state::paused && l.shuffle && l.repeat == live::repeat::all && l.can_go_next && l.can_go_back);
    CHECK(l.now && l.now->song_id == "so_1" && l.now->album_id == "al_1" && l.now->artist_id == "ar_1" && l.now->title == L"One");
    CHECK(l.now->artist == L"Ann" && l.now->album == L"Blue" && l.now->year == 2024 && l.now->cover == first);
    CHECK(l.now->album_rating == 3 && l.now->duration == 60000 && !held.here && held.place.now() == 1500);
    CHECK(l.devices.size() == 2 && l.devices[1].id == "d-phone" && l.devices[1].name == L"Phone" && l.devices[1].app == L"Segno");
    CHECK(l.devices[1].kind == device_kind::phone && l.lost && l.lost->name == L"Old" && l.lost->kind == device_kind::car);
    CHECK(l.playlist_id == "pl_1" && l.dj && l.dj->id == "st_1" && l.moving_to == "d-1");

    const auto playing = update_of<live_update>(all.at("playing"));
    CHECK(playing.live.state == live::state::playing && playing.holder_id == "d-1" && playing.holder_name == L"PC" && playing.place.now() >= 1500);
    CHECK(playing.live.devices.at(0).plays && !playing.live.devices[1].plays);
    CHECK(playing.here && playing.here->index == 0 && playing.here->song_id == "so_1" && playing.here->playing && playing.here->place.now() >= 1600);

    const auto load = read_command(all.at("load").dump());
    CHECK(load.what == player_command::does::load && load.current->start == 1 && load.current->song_id == "so_1" && load.current->suffix == "flac");
    CHECK(load.current->gain_db == -3.5 && load.next && load.next->start == 2 && load.ms == 1500 && load.fades_in && load.wanted_here);
}
