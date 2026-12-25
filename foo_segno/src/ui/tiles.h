#pragma once

#include "draw/highlight.h"
#include "ui/marked_cover.h"
#include "ui/page.h"

#include <span>
#include <string>
#include <vector>

namespace segno {

// One cover with what belongs to it. It opens something; ▶ on it plays that. Its marks: marked_cover.h.
struct tile {
    cover_id cover;
    std::vector<cover_id> mosaic; // as in cover_face
    std::wstring name, line; // line: the artist, the number of songs
    std::string album_id;    // empty: not an album
    std::string other_id;    // of an artist or a playlist
    int rating = 0;          // 0: shows none
    float heard = 0;         // of an unfinished album, else 0
    int left_in = 0;         // as in playing.h
    bool round = false;      // an artist: no marks and no ▶
};
std::vector<tile> tiles_of(std::span<const album> all, bool with_rating);

// Covers in rows that fill the width: at every width the last one of a row ends at the right edge, and the covers change size
// (REQ-BRW-02), or, where they have one, the gaps. In a list each has a small picture with its words beside it. Thousands of them are
// no more work than those in sight (FB-Q-02). For the keyboard it is one stop, and the arrow keys go from cover to cover.
//
// UI thread only; belongs to a page, which owns what the tiles stand for.
class tiles : public part {
public:
    struct look {
        enum class kind { covers, circles, list } of = kind::covers; // covers change their size, circles their gaps
        float gap = 0, most = 0; // between the covers, at least, and their largest side. A list has its own (look/measures.h)
        int words = 0;           // lines under each cover: the name, and the line
        int rows = 0;            // of covers; 0: as many as it takes
        std::wstring name = L"Albums"; // of all of them, for a screen reader
    };
    struct actions {
        std::function<void(size_t)> open, play;
        std::function<menu(size_t)> menu_of; // FB-UI-05
        std::function<dragged(size_t)> drag_of;
        std::function<void(int)> pointed; // the one the mouse has rested on, or -1
    };
    tiles(const page_tools& t, look l, actions a) : m_tools(t), m_look(l), m_do(std::move(a)) {}

    void show(std::vector<tile> all, std::vector<heading> headings = {});
    const std::vector<tile>& all() const { return m_all; }

    // The width decides everything else; the answer is the height that all of it takes.
    float lay(float left, float top, float width);
    float side() const { return m_side; }
    size_t in_a_page() const { return m_columns * static_cast<size_t>(std::max(1, m_look.rows)); } // with a number of rows
    size_t first() const { return m_first; }
    void turn(int pages);  // to the ones after or before, with a number of rows
    bool can_turn(int by) const { return m_look.rows == 0 ? false : by < 0 ? m_first > 0 : m_first + in_a_page() < m_all.size(); }

    float step(passed t) override;
    void draw(painter& p, const paints& c) override;
    void hover(std::optional<point> at) override;
    hint tip() const override;
    bool press(point at, mouse_press c) override;
    void drag(point at) override { m_drag.drag(at, m_tools); }
    void release(point at) override;
    void cancel() override { m_pressed = {}, m_drag.over(); }
    menu menu_at(std::optional<point> at) override;
    int stops() const override { return m_all.empty() ? 0 : 1; }
    void focus(int stop) override;
    rect focus_place() const override { return grown(place_of(m_chosen), is_list() ? 0 : cover_focus_away); }
    bool key(const key_press& k) override;
    spoken told(int stop, int row = -1) const override; // the rows are the covers, with a number of rows those that are shown
    void use(int, int row = -1) override;
    void choose(int, int row) override;

private:
    std::pair<size_t, size_t> shown() const { return {m_first, m_look.rows ? std::min(m_all.size(), m_first + in_a_page()) : m_all.size()}; } // from and to
    struct group {
        size_t start, end;
        float top;           // of its heading, or of its first row
        std::wstring text;
    };
    bool is_list() const { return m_look.of == look::kind::list; }
    float cell() const;
    float row_gap() const;
    struct head {
        float above, line, below;
    };
    head heads() const; // the room for a group's heading; above: not of the first
    float rows_top(const group& g) const;
    rect place_of(size_t index) const; // of the cover, or in a list of the row
    rect picture_of(size_t index) const;
    rect plate_of(size_t index) const; // all of it answers the mouse: the cover and its words
    rect with_plate(const rect& r) const; // where the plates reach out of what stands there
    void draw_heading(painter& p, const paints& c, const group& g) const;
    void draw_row(painter& p, const paints& c, size_t index);
    size_t group_of(size_t index) const;
    marked_cover cover_at(size_t index) const;
    cover_hover::target find(point at) const;
    void draw_tile(painter& p, const paints& c, size_t index);

    const page_tools& m_tools;
    const look m_look;
    const actions m_do;
    std::vector<tile> m_all;
    std::vector<heading> m_headings;
    std::vector<group> m_groups;
    size_t m_columns = 1, m_first = 0, m_chosen = 0;
    rect m_in{}; // of the covers and headings, without the plates
    float m_side = 0, m_wide = 0, m_gap = 0; // of a cover; of what one of them has; between them

    cover_hover m_hover;
    highlight m_light; // the plate, in a list and of circles
    cover_hover::target m_pressed;
    drag_start m_drag;
    spring m_way{1, 24};
    float m_way_side = 0;
};

} // namespace segno
