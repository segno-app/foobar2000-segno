#pragma once

#include "draw/painter.h"
#include "draw/spring.h"

#include <optional>

namespace segno {

// The plate under the row that the mouse is on. It glides from row to row, takes the size of each on its way, and fades out where it is
// when the mouse is on none (FB-UI-07). It lies on the list, so it goes along with it.
//
// UI thread only; every list has one of its own.
class highlight {
public:
    // The row under the mouse, or none. list: where the list stands now.
    void go(const std::optional<rect>& row, const rect& list);
    float step(passed t);
    void draw(painter& p, const colour& c, float corner, const rect& list) const; // under the rows

    float strength() const { return m_seen.x; }
    rect place() const { return {m_left.x, m_top.x, m_right.x, m_bottom.x}; } // in the list

private:
    spring m_left{0, 30, 0.1f}, m_top{0, 30, 0.1f}, m_right{0, 30, 0.1f}, m_bottom{0, 30, 0.1f}, m_seen{0, 18};
};

// The plate of a row, also of one that is selected: the next one's does not touch it.
rect row_plate(const rect& row);

} // namespace segno
