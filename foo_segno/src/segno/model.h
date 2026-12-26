#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// What the pages know of Segno: the parts of the bridge's JSON (bridge/include/segno_bridge.h) that something shows, under the same
// names. Texts are UTF-16, ready for drawing; ids stay as they come. Times are milliseconds.
namespace segno {

struct cover_id {
    std::string id; // empty: none
    bool generated = false;
    bool operator==(const cover_id&) const = default;
};

// An sRGB colour as Segno sends it.
struct rgb {
    uint8_t r = 0, g = 0, b = 0;
    bool operator==(const rgb&) const = default;
};

// The colours of a whole window from a cover, as Segno worked them out (§6.9).
struct window_colors {
    bool light = false;
    rgb ground, ink, accent;
    bool operator==(const window_colors&) const = default;
};

// Artist names with the way to each artist: the texts in a row make the whole line.
struct credit_part {
    std::wstring text;
    std::string artist_id; // empty: no link
};
using credit = std::vector<credit_part>;

// Segno's words for what a device is.
enum class device_kind { other, phone, tablet, laptop, desktop, car, web };

enum class progress { other, playing, unfinished, finished };

struct album {
    std::string id;
    std::wstring name, artist_name;
    credit by;
    int year = 0, original_year = 0; // 0: unknown
    int song_count = 0;
    int64_t duration = 0;
    cover_id cover;
    std::optional<window_colors> colors;
    int rating = 0; // 0: none
    segno::progress progress = progress::other;
    float heard = 0; // of an unfinished one, 0 to 1
    struct resume_at {
        int index;
        int64_t ms;
        int64_t when = 0;              // since 1970, 0: unknown
        std::optional<device_kind> by; // where that was; nothing: that device is not known any more
        std::string device_id;
        std::wstring device;
    };
    std::optional<resume_at> resume;
    // Only on the album's own page
    std::vector<std::wstring> genres;
    std::wstring label, catalogue, edition, media, format;
    int play_count = 0;
    int64_t created = 0, last_heard = 0; // since 1970, 0: unknown
    struct disc {
        int number;
        std::wstring title;
    };
    std::vector<disc> discs;
};

inline std::string artist_of(const credit& by) { // the first that leads somewhere
    for (const auto& one : by)
        if (!one.artist_id.empty()) return one.artist_id;
    return {};
}

struct song {
    std::string id, album_id;
    std::wstring title, album_name, artist_name, album_artist;
    credit by;
    int track = 0, disc = 0, year = 0;
    int64_t duration = 0;
    cover_id cover;
};

struct artist {
    std::string id;
    std::wstring name;
    std::wstring letter;
    int album_count = 0;
    cover_id cover;
    std::optional<window_colors> colors;
    // Only on the artist's own page
    std::vector<std::wstring> genres;
    int song_count = 0, play_count = 0;
    int64_t last_played = 0; // as last_heard
    double mean_rating = 0;  // of the albums, 0: none has one
};

struct playlist {
    std::string id;
    std::wstring name, owner, comment;
    int song_count = 0;
    int64_t duration = 0;
    cover_id cover;
    std::optional<window_colors> colors;
    std::vector<cover_id> mosaic;
    bool read_only = true; // not the user's own: it cannot be deleted
    int64_t version = 0;   // for deleting this one, and not a newer one
};

struct heading {
    size_t start; // the index of its first album
    std::wstring text;
};

enum class album_order { added, released, best_new, played, title };

struct album_list {
    std::vector<album> albums;
    std::vector<heading> headings;
};
struct album_page {
    segno::album album;
    std::vector<song> songs;
};
// The part of an artist's page that an album belongs to (REQ-BRW-05).
enum class release { albums, eps, singles, live, compilations, soundtracks, remixes, demos, bootlegs, interviews, appears_on };

struct artist_page {
    segno::artist artist;
    std::vector<album> albums;
    std::vector<release> sections; // of each album
};
struct playlist_page {
    segno::playlist playlist;
    std::vector<song> songs;
};
enum class result_kind { artists, albums, songs };
struct search_results {
    std::vector<artist> artists;
    std::vector<album> albums;
    std::vector<song> songs;
    int artists_total = 0, albums_total = 0, songs_total = 0; // all that Segno found
    std::optional<result_kind> best;                                // the first of this kind is what the words mean most likely
};

// One of Segno's DJs.
struct dj {
    std::string id;
    std::wstring name, about; // in one line
    enum class sign { waves, heart, bolt, sparkle, leaf } sign = sign::waves;
};

// One of the queues that were played, the last one first. The live queue may be among them.
struct earlier_queue {
    std::string id;
    std::wstring title; // empty: it has no name
    int64_t played_at = 0; // since 1970
    std::optional<device_kind> played_by; // nothing: that device is not known any more
    std::wstring device;                  // its name; empty: this computer
    struct album {
        std::wstring title;
        cover_id cover;
        int song_count = 0;
    };
    std::vector<album> albums;
    int resume = -1; // the album that it goes on in, and its songs before that place
    int done = 0;
    bool finished = false;
    int shown_from = 0, shown_to = 0; // the albums that a row of the menu shows, shown_to not included
};

enum class connection { signed_out, connecting, online, reconnecting, no_answer, server_error };

// The live queue and what this computer plays, whole and consistent: the songs belong to the ids, the place is now's.
struct live {
    struct entry {
        std::string song_id, album_id;
        const segno::song* song = nullptr; // null: not known yet. Valid as long as this live
        bool missing = false;              // gone from the library
    };
    std::string queue_id; // empty: no queue
    std::wstring name;
    std::string playlist_id; // it was started from this one; else empty
    struct playing_dj {
        std::string id;
        std::wstring name; // empty: not known yet
    };
    std::optional<playing_dj> dj;
    std::vector<entry> entries;
    int current = -1; // the row that plays, or -1
    enum class state { stopped, paused, playing } state = state::stopped;
    bool shuffle = false;
    enum class repeat { off, all, one } repeat = repeat::off;
    bool can_go_next = false, can_go_back = false;

    // The song that plays or is paused, also when the list does not have it yet.
    struct playing {
        std::string song_id, album_id, artist_id;
        std::wstring title, artist, album;
        int year = 0;
        cover_id cover;
        int album_rating = 0;
        int64_t duration = 0;
    };
    std::optional<playing> now;

    struct device {
        std::string id;
        std::wstring name, app;
        bool plays = false;
        device_kind kind = device_kind::other;
        bool here = false; // this computer
    };
    std::vector<device> devices; // the choices of Play On
    std::wstring elsewhere;      // the device that plays, when it is not this one
    device_kind elsewhere_kind = device_kind::other;
    bool here = false;           // this computer plays it
    std::string moving_to;       // the device that the music is on its way to; else empty
    struct lost_device {
        std::wstring name;
        device_kind kind = device_kind::other;
    };
    std::optional<lost_device> lost; // the other device that Segno lost while it played (REQ-CON-09)
};

enum class sign_in_fault {
    none,
    no_answer,
    bad_address,
    not_segno,
    wrong_credentials,
    too_many_attempts,
    app_too_old, // for this Segno
    server_too_old,
    other,
};

} // namespace segno
