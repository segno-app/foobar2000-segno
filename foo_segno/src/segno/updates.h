#pragma once

#include "segno/model.h"
#include "segno/place.h"

#include <string_view>
#include <variant>

// The JSON of the bridge (bridge/include/segno_bridge.h) as the pages' model. No other file knows its members.
//
// Any thread. What is not as described there becomes an exception (std::exception).
namespace segno {

// "live", before the songs are looked up for it
struct live_update {
    segno::live live; // its entries without songs; now is what Segno says
    std::string holder_id;
    std::wstring holder_name;
    running_place place;
    // What this computer plays, a moment ahead of the queue
    struct own {
        int index;
        std::string song_id;
        bool playing;
        running_place place;
    };
    std::optional<own> here;
};
struct queue_song {
    segno::song song;
    std::string suffix; // of the file, or empty
};
struct songs_update {
    std::vector<queue_song> songs;
    std::vector<std::string> missing;
};
struct rated_update {
    std::string album_id;
    int rating;
};
struct library_changed {};
struct notice_update {
    std::wstring text; // empty: nothing to say
    bool no_output = false;
};
struct nothing_new {}; // what no page shows, and what a later bridge may add
using update = std::variant<nothing_new, connection, live_update, songs_update, accent, rated_update, library_changed, notice_update>;
update read_update(std::string_view json);

album_list read_albums(std::string_view json);
std::vector<artist> read_artists(std::string_view json);
std::vector<playlist> read_playlists(std::string_view json);
album_page read_album(std::string_view json);
artist_page read_artist(std::string_view json);
std::vector<std::string> read_song_ids(std::string_view json); // of an album's or a playlist's page
search_results read_search(std::string_view json);

// What foobar2000 has to play
struct cue {
    uint64_t start; // 0: none
    std::string song_id;
    bool is_flac;
    double gain_db;
};
struct player_command {
    enum class does { nothing, load, next, seek, stop, fade_out } what = does::nothing;
    std::optional<cue> current, next;
    int64_t ms = 0;
    bool fades_in = false;
};
player_command read_command(std::string_view json);

} // namespace segno
