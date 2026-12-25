#pragma once

#include "draw/painter.h"
#include "segno/service.h"

#include <optional>
#include <string>
#include <vector>

namespace segno {

class pictures;
struct page_tools;

// What the mouse carries: songs of the queue that move in it, or music from a page that is added to it (REQ-QUE-02). It holds what was
// shown when it was picked up.
struct dragged {
    std::vector<service::queue_row> rows; // of the queue; empty: it is music
    service::source of;
    std::wstring title;
    cover_id cover;
    bool round = false; // an artist
};
dragged dragged_album(const album& a);
std::optional<dragged> dragged_playing(const live& l); // its album
dragged dragged_artist(const artist& a);
dragged dragged_playlist(const playlist& l);
dragged dragged_songs(const std::vector<const song*>& songs);

// For a part that music can be dragged from: a press becomes a drag once the mouse has gone some way.
class drag_start {
public:
    void press(point at, std::optional<dragged> what) { m_from = at, m_what = std::move(what); }
    void over() { m_what.reset(); }
    // True: it is carried now, and the press ends with part::cancel(), which has been called already.
    bool drag(point at, const page_tools& t);

private:
    point m_from{};
    std::optional<dragged> m_what;
};

// The same small picture for everything (design guide §3).
void draw_dragged(painter& p, const paints& c, pictures& covers, const dragged& what, point at, const rect& panel);

} // namespace segno
