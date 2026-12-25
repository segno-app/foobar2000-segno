#pragma once

#include "segno/updates.h"

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <map>
#include <mutex>
#include <span>
#include <unordered_map>

namespace segno {

// The starts that Segno Core ordered: which of them may sound, and what became of them. foobar2000 opens a song by its start.
//
// Any thread: the core orders on one, foobar2000 decodes on others, the player decides on the UI thread. Lives as long as the
// component, because a decoder can outlast everything else.
class starts {
public:
    using clock = std::chrono::steady_clock;

    void learn(const songs_update& songs);              // the live queue's, for names and file types
    void order(const cue& c, bool fades_in);            // before foobar2000 hears of it
    void allow(uint64_t current, uint64_t next);        // only these two may sound from now on; 0: none
    bool allowed(uint64_t start) const;
    // Waits until the start may sound: true. False: others sound now, or given_up() says so; wake() asks it again. While nothing may
    // sound, as in a pause, it goes on waiting.
    bool wait(uint64_t start, const std::function<bool()>& given_up);
    void wake();

    struct facts {
        std::string song_id, suffix; // suffix as Segno names the file, or empty
        bool is_flac = false;
        double gain_db = 0;
        std::optional<segno::song> song;
    };
    std::optional<facts> find(uint64_t start) const;
    void fade(uint64_t start); // it goes on in the middle, so it comes up from silence (REQ-SND-08)
    bool fades_in(uint64_t start) const;

    enum class fate { fine, broke, damaged }; // broke: its bytes stopped coming. damaged: no decoder could go on with them
    void ended_badly(uint64_t start, fate f);
    void gave_sound(uint64_t start); // its decoder did
    fate fate_of(uint64_t start) const;
    bool has_given_sound(uint64_t start) const;
    void finished(uint64_t start, bool is); // decoded to its end
    bool has_finished(uint64_t start) const;

    // Around a read that may wait for the network
    void reads(uint64_t start, bool begins);
    std::chrono::milliseconds waits_for(uint64_t start, clock::time_point now = clock::now()) const;

private:
    struct entry {
        cue what;
        bool fades_in = false, gave_sound = false, finished = false;
        fate fate = fate::fine;
        std::optional<clock::time_point> reading_since;
    };
    const entry* get(uint64_t start) const;
    entry* get(uint64_t start);

    mutable std::mutex m_lock; // for all below
    std::condition_variable m_changed;
    std::map<uint64_t, entry> m_entries; // the last ones, and m_open for as long as it is that
    std::unordered_map<std::string, queue_song> m_songs;
    uint64_t m_current = 0, m_next = 0;
    uint64_t m_open = 0; // the last m_current: a paused song goes on in it, under ever new numbers for the core
};

// The ending that foobar2000's decoders know a song by: Segno's suffix, else what its first bytes say, else "mp3", which has no mark
// of its own.
constexpr size_t enough_to_tell = 64;
std::string file_type(const starts::facts& song, std::span<const std::byte> first_bytes);

} // namespace segno
