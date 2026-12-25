#pragma once

#include "ui/song_list.h"

namespace segno {

// The live queue's songs, beside the page and in Now Playing. They can be removed and moved, and music can be dropped between them
// (REQ-QUE-02). What is moved stays where it is until Segno's list has it at its new place. UI thread only.
class queue_list : public song_scroll {
public:
    queue_list(const page_tools& t, song_list::look l);
    void on_play(std::function<void()> f) { m_on_play = std::move(f); } // before a song of it is started

    void show(std::vector<song_line> lines, std::optional<size_t> now, wchar_t sign, bool other_music);

    // The mouse carries something over it, or nothing any more. Where it could land stands a line.
    void carry(std::optional<point> at, const dragged& what);
    void drop(const dragged& what); // where the line stands

    float step(passed t) override; // scrolls while something is carried at its ends
    void draw(painter& p, const paints& c) override { draw_with(p, c, m_rows.playing_index()); }
    void draw_with(painter& p, const paints& c, std::optional<size_t> now_row);
    bool key(const key_press& k) override; // Del, and Alt with Up and Down

private:
    std::string id_at(size_t row) const; // of the queue, as it is shown
    void move(std::vector<service::queue_row> rows, size_t gap);
    // One song further, or one album when they are one.
    std::optional<size_t> gap_beside(const std::vector<service::queue_row>& rows, bool album, bool down) const;
    segno::told answered();

    const page_tools& m_tools;
    std::function<void()> m_on_play;
    std::optional<point> m_over;
    std::optional<song_list::gap> m_gap;
    std::string m_before, m_after; // beside it
    // What the user has removed here, until Segno's list is without it: then the row that is there now is highlighted, as in Windows' own
    // lists, and Del can go on.
    struct removal {
        std::vector<std::string> before, after; // the songs of the queue
        bool album;
    };
    std::optional<removal> m_removed;
    bool m_waits = false;          // for the answer to an edit: until then the keys have nothing to go on from
};

} // namespace segno
