#pragma once

#include "segno/starts.h"

#include <segno_bridge.h>

namespace segno {

// foobar2000's playback as the player needs it. UI thread. What foobar2000 reports of these calls does not go to the player as something
// the user did.
class sound {
public:
    virtual void start(uint64_t start, int64_t ms) = 0; // in place of whatever plays
    virtual void follow(uint64_t start) = 0;            // after the current one without a gap; 0: nothing
    virtual void hold() = 0; // nothing of the user's own comes after the current one, until the next start() or follow()
    virtual void seek(int64_t ms) = 0;
    virtual void pause() = 0; // and nothing of what was decoded is left to be heard
    virtual void resume(int64_t ms) = 0;
    virtual void stop() = 0;
    virtual int64_t place() const = 0;

protected:
    ~sound() = default;
};

// Between Segno Core's commands and foobar2000's playback, where the user has a say too (FB-PLY). It decides and knows the order of
// things; how foobar2000 does them is sound's matter.
//
// Nothing sounds that Segno did not grant: only what starts::allow() names gives samples, whatever foobar2000 is told by whom.
//
// UI thread only.
class player {
public:
    enum class press { play, play_here, pause, pause_here, next, previous, seek };
    struct core {
        std::function<void(segno_player_event_kind, uint64_t start, uint64_t value)> tell;
        std::function<void(press, int64_t ms)> press;
        std::function<bool()> can_go_next;
    };
    using clock = starts::clock;

    player(starts& all, sound& out, core to) : m_starts(all), m_sound(out), m_core(std::move(to)) {}

    void command(const player_command& c, clock::time_point now = clock::now());
    // The user pressed something on this computer that may start music here.
    void pressed_here(clock::time_point now = clock::now()) { m_pressed = now; }
    // True once after a start that a file of the user's own refused: the core's notice about a missing output means that one.
    bool has_refused() { return std::exchange(m_refused, false); }

    // ---- What foobar2000 reports, all of it the user's doing or its own
    enum class start_by { next, previous, user, foobar2000 }; // foobar2000: it goes on where it was closed
    void starting(start_by how);
    void refused(uint64_t start, clock::time_point now = clock::now()); // it wanted to play a start that may not sound
    void plays(uint64_t start);                                         // a track is heard; 0: a file of the user's own
    void paused(bool on, clock::time_point now = clock::now());
    void sought(int64_t ms);
    enum class stop_by { user, end, after_current, other };
    void stopped(stop_by how);
    void look(clock::time_point now = clock::now()); // several times a second while plays_segno()

    bool plays_segno() const { return m_ours && m_start; }

private:
    void load(const player_command& c, clock::time_point now);
    void tell(segno_player_event_kind kind, uint64_t start, uint64_t value = 0) { m_core.tell(kind, start, value); }
    void let_go(); // foobar2000 is not on a song of ours any more
    bool ended_badly();
    void heard();
    void end(); // of the song that was heard

    starts& m_starts;
    sound& m_sound;
    core m_core;

    cue m_current{};
    uint64_t m_start = 0;  // what the core takes for playing here; 0: its player is empty
    uint64_t m_opened = 0; // the start that foobar2000 has open for it: an older one, when the song was paused in between
    uint64_t m_next = 0;
    uint64_t m_held = 0;   // the next one that cannot be played, so that foobar2000 has to wait after the current one
    bool m_ours = false;   // foobar2000 plays, starts or holds a song of ours
    bool m_own = false;    // it plays a file of the user's own
    bool m_seen = false;   // foobar2000 told that m_opened plays
    bool m_heard = false;  // the core knows that m_start sounds
    int64_t m_place = 0;   // the last one seen
    std::optional<start_by> m_starting;
    std::optional<int64_t> m_sought; // the user's seek, which the core will repeat
    std::optional<clock::time_point> m_pressed;
    clock::time_point m_told{};
    bool m_refused = false;
};

} // namespace segno
