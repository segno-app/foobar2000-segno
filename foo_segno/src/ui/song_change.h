#pragma once

#include "draw/circles.h"
#include "draw/headline.h"
#include "look/colours.h"

#include <string>
#include <vector>

namespace segno {

// What belongs to one song in Now Playing: its cover's colours and its words. An older one is kept until a newer one has covered it.
struct playing_look {
    paints colours;
    headline title;
    rect title_place{}, artist_place{}, album_place{}, stars_place{};
    std::wstring artist, album;
    int rating = -1; // -1: no stars
    std::optional<size_t> row;
};

// How a large cover stands while it moves.
struct cover_pose {
    float aside = 0;    // in parts of its side, to the right
    float scale = 1;
    float turn = 0;     // round its upright axis, in degrees
    float strength = 1; // 0: not to be seen
};

// Now Playing's way from one song to the next (FB-UI-07). Each new look spreads as a circle over the ones before it, at most three at
// once, and a new cover swings in from the side that the music goes to while the old one steps back. It knows times and places, and
// draws nothing.
//
// UI thread only; a member of now_playing.
class song_change {
public:
    enum class swing { none, from_left, from_right };

    explicit song_change(const paints& c) : m_looks({c}) {}
    void begin(playing_look to, point from, swing cover);
    void finish(); // all of it is at its end
    bool step(passed t); // true while it goes on
    bool moves() const { return m_looks.moves() || m_cover.x != m_cover.to; }

    const playing_look& under() const { return m_looks.under(); } // what the circles spread over
    const std::vector<segno::circles<playing_look>::circle>& circles() const { return m_looks.all(); } // the newest last
    playing_look& newest() { return m_looks.newest(); }
    const playing_look& newest() const { return m_looks.newest(); }
    const playing_look& seen() const { return m_looks.seen(); } // the newest that has passed half its way: what stands outside of the page goes with it

    cover_pose coming() const;
    cover_pose leaving() const; // with no strength left once it has gone

private:
    segno::circles<playing_look> m_looks;
    spring m_cover{1, 9};
    float m_side = 1; // where the new cover comes from: -1 left, 1 right
};

} // namespace segno
