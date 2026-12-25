#pragma once

#include <cstdint>
#include <string>

// How foobar2000 names a song of Segno's: segno://<start>/<song id>. With an ending, as in segno://<start>/<song id>.flac, it is the
// song's file itself, for foobar2000's decoders; without one it is what a playlist holds.
struct song_path {
    uint64_t start = 0; // 0: it is none
    std::string song_id;
    bool is_file = false;
};
song_path read_song_path(const char* path);
std::string to_song_path(uint64_t start, const std::string& song_id);
