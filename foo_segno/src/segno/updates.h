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
        int index; // -1: the queue does not have it
        std::string song_id;
        bool playing;
        running_place place;
    };
    std::optional<own> here;
};
struct songs_update {
    std::vector<song> songs;
    std::vector<std::string> missing;
};
struct rated_update {
    std::string album_id;
    int rating;
};
struct library_changed {};
struct notice_update {
    std::wstring text; // empty: nothing to say
};
struct nothing_new {}; // what no page shows, and what a later bridge may add
using update = std::variant<nothing_new, connection, live_update, songs_update, accent, rated_update, library_changed, notice_update>;
update read_update(std::string_view json);

album_list read_albums(std::string_view json);
std::vector<artist> read_artists(std::string_view json);
std::vector<playlist> read_playlists(std::string_view json);
album_page read_album(std::string_view json);
artist_page read_artist(std::string_view json);
search_results read_search(std::string_view json);
std::vector<float> read_waveform(std::string_view json);

std::string colour_name(uint32_t colour); // "#rrggbb"

// What foobar2000 has to play
struct cue {
    uint64_t start; // 0: none
    std::string song_id;
    std::string suffix; // of the file, or empty
    double gain_db;
};
struct player_command {
    enum class does { nothing, load, next, seek, stop, fade_out } what = does::nothing;
    std::optional<cue> current, next;
    int64_t ms = 0;
    bool fades_in = false;
    bool wanted_here = false; // pressed on this computer, or a Play On to it
};
player_command read_command(std::string_view json);

} // namespace segno
