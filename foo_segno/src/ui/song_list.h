#pragma once

#include "draw/highlight.h"
#include "draw/scroller.h"
#include "look/measures.h"
#include "ui/marked_cover.h"
#include "ui/page.h"
#include "ui/row_glide.h"

#include <array>

namespace segno {

// One line of a list of songs, ready to be drawn.
struct song_line {
    enum class kind { song, single, album, disc } of = kind::song; // single: with cover and artist, outside of an album; disc: a heading
    std::wstring number, title, line, length;
    cover_id cover;
    std::string song_id; // for an album its first song's, and so is index
    size_t index = 0;    // the song's place in the queue or on the album
    bool missing = false;
    bool best = false; // what Enter in the search box opens
    bool operator==(const song_line&) const = default;
    bool is_song() const { return of == kind::song || of == kind::single; }
};

// Rows of songs. A click selects, with Ctrl and Shift several, on an album's heading all of its songs; a double click or Enter plays;
// the arrow keys go from row to row. ▶, in the place of the number or on a single song's cover under the mouse, plays at once, and
// pauses the song that plays (REQ-P-05). It stands in something that scrolls and draws only what is in sight. UI thread only.
class song_list : public part {
public:
    struct look {
        float row;                      // height
        type title, title_now, fine;    // fine: number and length
        float number, length;           // widths of their columns
        float played = 1;               // how strong the songs before the playing one are (when !played_ink)
        float cover = 36;               // of a single song
        float single = measure::queue_single; // the height of its row
        float cover_gap = measure::queue_cover_gap;
        float cover_corner = 0;         // 0: cover_corner(side)
        bool bars = false;              // Now Playing's song list C: dancing bars and cover on album change
        bool played_ink = false;        // played songs use ink_secondary + played_cover instead of fading the row
        bool center_number = false;     // track number centred in its column
    };
    struct actions {
        std::function<void(const song_line&)> play;
        std::function<menu(size_t line)> menu_of; // FB-UI-05
        std::function<dragged(size_t line)> drag_of; // all that is selected
    };
    song_list(const page_tools& t, look l, actions a) : m_tools(t), m_look(l), m_do(std::move(a)) {}

    // What was selected still is, also at another place. glides: it is the same list that has changed, and its rows go to their new places.
    void show(std::vector<song_line> lines, bool glides = false);
    const std::vector<song_line>& lines() const { return m_lines; }
    // The songs that this line stands for: a heading's, all that are selected when it is one of them, or itself.
    std::vector<service::queue_row> rows_of(size_t line) const;
    std::vector<service::queue_row> selected() const; // all that are highlighted
    std::vector<const song*> songs_from(const std::vector<song>& all, size_t line) const; // the same, when the lines stand for these
    int chosen() const { return m_chosen; } // the line that has the keyboard, or -1
    // That line is highlighted when nothing else is. Without `album` a heading gives way to its first song.
    void select_chosen(bool album);
    // Where something dropped at this height lands: before this song of the queue, and where the line stands that says so.
    struct gap {
        size_t before;
        float line;
    };
    std::optional<gap> gap_at(float y) const;
    void playing(std::optional<size_t> index, wchar_t sign); // which song has the mark
    std::optional<size_t> playing_index() const { return m_now; }
    void bars_in_sight(bool on) { m_bars_in_sight = on; }
    std::array<float, 4> bar_heights() const; // current heights of the four bars, in logical pixels
    std::vector<float> tops_of(const std::vector<song_line>& lines) const;
    float lay(float left, float top, float width);           // gives its height. Plates stand out on both sides
    std::optional<rect> playing_place() const;
    float line_from(float y) const; // where the line begins that has this height in it, both from the top of the list

    void draw(painter& p, const paints& c) override { draw_with(p, c, m_now); }
    void draw_with(painter& p, const paints& c, std::optional<size_t> now_row) const;
    float step(passed t) override;
    void hover(std::optional<point> at) override;
    hint tip() const override;
    bool press(point at, mouse_press c) override;
    void drag(point at) override { m_drag.drag(at, m_tools); }
    void release(point at) override;
    void cancel() override { m_select_later = -1, m_play_pressed = {}, m_drag.over(); }
    menu menu_at(std::optional<point> at) override;
    int stops() const override { return m_lines.empty() ? 0 : 1; }
    rect focus_place() const override { return place_of(m_chosen < 0 ? 0 : static_cast<size_t>(m_chosen)); }
    void focus(int stop) override;
    bool key(const key_press& k) override;
    spoken told(int stop, int row = -1) const override; // the rows are the lines
    void use(int, int row = -1) override;
    void choose(int, int row) override { choose(row, 1, false); }

private:
    float height_of(const song_line& l) const;
    rect place_of(size_t line) const;
    int find(point at) const;
    marked_cover cover_of(const song_line& l) const; // for a song without a cover of its own it says what ▶ does
    // In a row at this place.
    rect cover_place(const song_line& l, const rect& row) const;
    rect number_place(const rect& row) const;
    cover_hover::target target_at(point at) const;
    void choose(int from, int by, bool range); // the next that can be chosen
    std::pair<size_t, size_t> songs_of(size_t line) const; // the lines from and to: more than one for a heading
    void select(size_t line, bool more, bool range);
    bool is_selected(size_t line) const; // a heading, when all its songs are
    bool forget_selection(); // false: there was none
    void keep_selection(const std::vector<song_line>& next);
    bool is_now(const song_line& l) const { return l.is_song() && m_now == l.index; }
    void glide(const std::vector<song_line>& next, const std::vector<float>& tops);
    static constexpr int gone = -2; // in the place of a line's index: it is not in the list any more
    void draw_line(painter& p, const paints& c, const song_line& l, const rect& r, int i, std::optional<size_t> now_row) const;
    void draw_number(painter& p, const paints& c, const song_line& l, const rect& r, int i, bool now) const;
    void draw_bars(painter& p, float left, float foot, const colour& c) const;
    void press_play(const song_line& l); // what ▶ does

    const page_tools& m_tools;
    const look m_look;
    const actions m_do;
    std::vector<song_line> m_lines;
    std::vector<float> m_tops; // of each line, from the top; one more for the end
    row_glide m_glide;
    std::vector<song_line> m_before; // the lines that the glide's rows of before are of
    std::optional<size_t> m_now;
    wchar_t m_sign = 0;
    int m_chosen = -1;
    cover_hover m_hover{true};
    highlight m_light;
    cover_hover::target m_play_pressed; // the ▶ that a press began on
    std::vector<bool> m_selected; // of each line; only songs are
    size_t m_from = 0;            // where a range with Shift begins
    std::optional<song_line> m_clicked; // a double click has to be on one song, not on what has come into its place
    int m_select_later = -1;            // pressed among others that are selected: they can be dragged, and a click selects only this one
    drag_start m_drag;
    bool m_keys = false;                // the keyboard chose the row: only then it has a ring, or when it is not highlighted
    std::array<float, 4> m_bars{};      // 0 to 1, smoothed sound levels for the four dancing bars
    bool m_bars_in_sight = true;
};

// The same in a place of its own that scrolls and follows the playing song: it stands a third down at first, and goes along later only
// if the song before was in sight (design guide §6).
class song_scroll : public composite {
public:
    song_scroll(const page_tools& t, song_list::look l, song_list::actions a) : m_rows(t, l, std::move(a)) { consist_of({&m_rows}); }
    const song_list& rows() const { return m_rows; }
    void fade(bool top, float bottom) { m_scroll.fade_top = top, m_scroll.fade_bottom = bottom; }
    void show(std::vector<song_line> lines, std::optional<size_t> now, wchar_t sign, bool other_music);
    void place(const rect& area) override;
    float step(passed t) override;
    void draw_with(painter& p, const paints& c, std::optional<size_t> now_row);

protected:
    song_list m_rows;

private:
    void lay();
    bool in_sight(const rect& r) const;
    bool playing_visible() const;
    bool m_go_to_playing = false; // as soon as the place is known
    bool m_jump_to_playing = true; // true on open or another queue; false glides smoothly on next song
};

} // namespace segno
