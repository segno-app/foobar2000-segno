#pragma once

#include "look/measures.h"
#include "ui/cover_picture.h"
#include "ui/part.h"
#include "ui/playing.h"

// A cover with its marks (design guide §4), the second of three layers. It alone decides which of them show and where a click plays;
// what it stands for and what a click does is the matter of the tile or the row around it.
namespace segno {

// What is known of the music behind a cover.
struct marked_cover {
    cover_face face;
    bool now = false;   // it is what plays or is paused in the live queue
    int rating = 0;     // 0: shows none
    float heard = 0;    // of an unfinished album, else 0
    int left_in = 0;    // as in playing.h
    bool plays = true;  // ▶ starts it: not an artist, nor an album's heading in the queue, where a click selects
    bool pauses = false; // and while it plays Pause stands there: a song in a list
};
marked_cover cover_of(const live& l, const album& a, bool with_rating = false);
marked_cover cover_of(const live& l, const artist& a);

// From 64 on a cover has marks. A smaller one has none.
bool is_marked(float side);
std::wstring play_word(const live& l, const marked_cover& of); // what ▶ does
// Its sign alone, or that of Pause; `high` is the height of the triangle.
void draw_play_sign(painter& p, point middle, float high, bool pause, const colour& c);
std::wstring words_of_marks(const live& l, const marked_cover& of); // for a screen reader

// Where the mouse is among the covers of a list, and ▶. On a cover with marks it is a disc in the corner; all of a smaller one is ▶, and
// gets dark. On a tile it comes once the mouse has rested there, in a row at once. Until ▶ is there, a click is for the tile or the row.
// UI thread only; a member of the list.
class cover_hover {
public:
    explicit cover_hover(bool in_rows = false) : m_in_rows(in_rows) {}
    struct target {
        int index = -1;       // of the cover, or -1
        bool on_play = false; // a click plays
        bool operator==(const target&) const = default;
    };
    // Which target this place is, on the cover with this index.
    target find(const live& l, const marked_cover& of, int index, const rect& cover, point at) const;
    void hover(target now);
    const target& pointed() const { return m_pointed; }
    bool rested() const { return m_pointed.index >= 0 && m_rested >= measure::hover_rest; }
    float coming(int index) const { return m_pointed.index == index ? m_play.x : 0; } // how far ▶ is there, 0 to 1
    float step(passed t); // as in spring.h
    hint tip(const live& l, const marked_cover& of, const rect& cover) const; // of the pointed one
    // The second click of a double click does nothing where the first one has played.
    bool press(target at, bool twice);

    void draw(painter& p, const paints& c, const rect& r, pictures& covers, const live& l, const marked_cover& of, int index) const;

private:
    rect play_place(const rect& cover) const;
    void draw_play(painter& p, const paints& c, const rect& r, const live& l, const marked_cover& of) const;
    const bool m_in_rows;
    target m_pointed;
    float m_rested = 0; // how long the mouse has been on this cover
    spring m_play{0, 40};
    bool m_played = false;
};

// A name in a list, with the playing sign before it (design guide §5).
void draw_name(painter& p, const paints& c, const live& l, type t, const std::wstring& name, const rect& r, bool now, const colour& ink, side at = side::left);

} // namespace segno
