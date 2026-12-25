#pragma once

#include "segno/player.h"

#include <foobar2000/SDK/foobar2000.h>

// foobar2000's playback, for the player (segno/player.h).
//
// foobar2000 plays from playlists, so there is one of our own, "Segno", while songs of Segno's play: it holds the current one and the
// next. A lock keeps the user's hands off it, no other playlist is touched (FB-PLY-05), and it goes when foobar2000 closes. The next
// song waits in foobar2000's playback queue, which counts before any playback order: so that setting stays the user's. What the user has
// put into that queue waits behind it (FB-PLY-06).
//
// Main thread only.
class playback final : public segno::sound {
public:
    void start(uint64_t start, int64_t ms) override;
    void follow(uint64_t start) override;
    void hold() override;
    void seek(int64_t ms) override;
    void pause() override;
    void resume(int64_t ms) override;
    void stop() override;
    int64_t place() const override;

    // What foobar2000 tells its components
    void on_starting(playback_control::t_track_command c);
    void on_new_track(const char* path);
    void on_stop(playback_control::t_stop_reason why);
    void on_seek(double seconds);
    void on_pause(bool on);

    void on_playlist_moved(size_t to) { m_playlist = to; }
    void on_playlist_removed() { m_playlist = SIZE_MAX; }
    bool is_ours() const { return m_ours > 0; } // what happens now is our own doing
    void leave();                               // foobar2000 closes

private:
    // foobar2000 does not take commands from inside of its callbacks: then it gets them on the next turn, in their order.
    void outside(std::function<void()> f);
    void outside_of_this(std::function<void()> f); // not at all when a start of ours came first
    void do_start(uint64_t start, int64_t ms);
    void do_follow(uint64_t start);
    void do_seek(int64_t ms);
    void do_pause(bool on);
    void do_stop();
    void arrived(); // the song that was started is open
    bool make_playlist();
    // foobar2000's playback queue
    void take_ours();
    void take_users(); // to m_users, and nothing stays in it
    void give_back();
    void drop_next(); // of ours
    void look_on();   // the player wants to see how the place moves, as long as it plays
    static void CALLBACK on_timer(HWND, UINT, UINT_PTR, DWORD);

    size_t m_playlist = SIZE_MAX; // SIZE_MAX: there is none
    std::vector<uint64_t> m_items; // the starts in it
    uint64_t m_open = 0;           // the one that foobar2000 plays or is to open
    bool m_opening = false;        // it has not said yet that it plays
    int64_t m_from = 0;            // where that one begins
    bool m_paused = false;         // as we want it
    std::optional<uint64_t> m_follow; // what comes after it, asked for while it opens
    std::vector<t_playback_queue_item> m_users; // the user's part of foobar2000's queue, while it would be played too early
    int64_t m_sought = -1;         // our last seek: foobar2000 reports it like the user's
    uint64_t m_count = 0;          // of our starts
    int m_ours = 0, m_inside = 0;
    UINT_PTR m_timer = 0;
};
playback& the_playback();

// One that was left behind when foobar2000 did not close in the ordinary way
void remove_left_playlist();
