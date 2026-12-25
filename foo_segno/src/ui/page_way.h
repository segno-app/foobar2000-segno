#pragma once

#include "draw/circles.h"
#include "look/colours.h"

#include <functional>

namespace segno {

// One page as it lies on the panel. Only the one in front is drawn anew in every frame; the others are pictures of the whole panel, taken
// when they were left: drawing two pages in each frame would take too long (FB-Q-02).
struct page_look {
    int page = 0; // part::number()
    paints colours;
    rect words{};       // where its own pieces are; beside them stands what all pages have
    bool again = false; // the same page as before in other colours: only the circle's edge runs through it
    ComPtr<ID2D1Bitmap1> picture;
};

// The way from page to page (FB-UI-07): the next one grows as a circle over the last one, and on the way back it shrinks to where it came
// from.
//
// UI thread only; a member of the frame, which draws what is in front.
class page_way {
public:
    using pace = circles<page_look>::pace;
    using circle = circles<page_look>::circle;

    explicit page_way(page_look first) : m_looks(std::move(first)) {}

    // left: the front as it was, with its picture.
    void open(page_look next, point from, pace in, page_look left);
    void back(page_look before, point to, pace out, page_look left);
    void jump(page_look now); // without a way
    void finish();
    bool step(passed t); // true while it goes on
    bool moves() const { return m_looks.moves(); }

    page_look& front() { return m_looks.newest(); }
    const page_look& front() const { return m_looks.newest(); }
    const page_look& seen() const { return m_looks.seen(); } // for what stands outside of the panel
    const page_look& at(point p, const rect& all) const;     // what is to be seen there
    page_look* leaving(int page);                            // that one on its way back, if it is
    const circles<page_look>& looks() const { return m_looks; }

    bool can_draw(unsigned device); // the pictures are all there: they belong to one graphics device
    // front draws that one: whole, or as far as the circle has come.
    void draw(painter& p, const rect& all, const std::function<void(const circle*)>& front) const;

private:
    circles<page_look> m_looks;
    unsigned m_device = 0;
};

} // namespace segno
