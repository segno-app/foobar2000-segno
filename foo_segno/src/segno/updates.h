#pragma once

#include "segno/place.h"
#include "segno/service.h"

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
    std::wstring text;                // empty: nothing to say
    outcome why = outcome::refused;   // of the press that it is about
    std::string disliked = {};        // the album, when it says yes to a dislike
};
struct pressed_update {
    uint64_t press;
    bool done; // else a notice before it has said why, or nobody waits for it any more
};
struct queues_update {
    std::vector<earlier_queue> queues;
    std::vector<std::string> played_by; // the ids of their devices
};
struct nothing_new {}; // what no page shows, and what a later bridge may add
using update = std::variant<nothing_new, connection, live_update, songs_update, accent, rated_update, library_changed, notice_update,
                            pressed_update, queues_update>;
update read_update(std::string_view json);

album_list read_albums(std::string_view json);
std::vector<artist> read_artists(std::string_view json);
std::vector<playlist> read_playlists(std::string_view json);
album_page read_album(std::string_view json);
artist_page read_artist(std::string_view json);
playlist_page read_playlist(std::string_view json);
std::vector<dj> read_djs(std::string_view json);
search_results read_search(std::string_view json);
std::vector<float> read_waveform(std::string_view json);

outcome read_deletion(std::string_view json); // done, or changed: it is another version by now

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
