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

constexpr accent colours{0x102030, 0xFFFFFF, 0x000001, 0x000010, 0.5};
const cover_id first{"cv_1"}, second{"cv_2"};

void check_all(const album& a) {
    CHECK(a.id == "al_1" && a.name == L"Blue" && a.artist_name == L"Ann" && a.by.at(0).text == L"Ann" && a.by[0].artist_id == "ar_1");
    CHECK(a.year == 2024 && a.original_year == 1999 && a.song_count == 4 && a.duration == 240000 && a.cover == first && a.accent == colours);
    CHECK(a.rating == 3 && a.progress == progress::unfinished && near_to(a.heard, 0.375f));
    CHECK(a.resume && a.resume->index == 1 && a.resume->ms == 30000 && a.resume->device == L"Phone");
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
    CHECK(p.mosaic == std::vector{first});
}

} // namespace

TEST(what_the_bridge_writes_about_music, "every member of the bridge's albums, songs, artists and playlists arrives (REQ-BRW)") {
    const json all = written();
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
}

TEST(what_the_bridge_writes_about_the_queue, "every member of the bridge's updates and commands arrives (REQ-CON)") {
    json all = written();
    CHECK(update_of<connection>(all.at("connection")) == connection::online);
    const auto songs = update_of<songs_update>(all.at("songs"));
    check_all(songs.songs.at(0));
    CHECK((songs.missing == std::vector<std::string>{"so_2", "so_3", "so_4"}));
    CHECK(update_of<accent>(all.at("colour")) == colours);
    const auto rated = update_of<rated_update>(all.at("rated"));
    CHECK(rated.album_id == "al_1" && rated.rating == 4);
    CHECK(update_of<notice_update>(all.at("notice")).text == L"The queue changed meanwhile");

    const auto held = update_of<live_update>(all.at("live"));
    const live& l = held.live;
    CHECK(l.queue_id == "q_1" && l.name == L"Mine" && l.entries.size() == 4 && l.entries[3].song_id == "so_4" && l.entries[3].album_id == "al_2");
    CHECK(l.current == 0 && l.state == live::state::paused && l.shuffle && l.repeat == live::repeat::all && l.can_go_next && l.can_go_back);
    CHECK(l.now && l.now->song_id == "so_1" && l.now->album_id == "al_1" && l.now->artist_id == "ar_1" && l.now->title == L"One");
    CHECK(l.now->artist == L"Ann" && l.now->album == L"Blue" && l.now->year == 2024 && l.now->cover == first);
    CHECK(l.now->album_rating == 3 && l.now->duration == 60000 && !held.here && held.place.now() == 1500);
    CHECK(l.devices.size() == 2 && l.devices[1].id == "d-phone" && l.devices[1].name == L"Phone" && l.devices[1].app == L"Segno");

    const auto playing = update_of<live_update>(all.at("playing"));
    CHECK(playing.live.state == live::state::playing && playing.holder_id == "d-1" && playing.holder_name == L"PC" && playing.place.now() >= 1500);
    CHECK(playing.live.devices.at(0).plays && !playing.live.devices[1].plays);
    CHECK(playing.here && playing.here->index == 0 && playing.here->song_id == "so_1" && playing.here->playing && playing.here->place.now() >= 1600);

    const auto load = read_command(all.at("load").dump());
    CHECK(load.what == player_command::does::load && load.current->start == 1 && load.current->song_id == "so_1" && load.current->suffix == "flac");
    CHECK(load.current->gain_db == -3.5 && load.next && load.next->start == 2 && load.ms == 1500 && load.fades_in && load.wanted_here);
}
