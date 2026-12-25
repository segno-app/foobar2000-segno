#pragma once

#include "draw/painter.h"
#include "draw/spring.h"
#include "look/measures.h"

namespace segno {

// A smoothly scrolling area with its bar. Content that goes on fades at the area's ends.
//
// UI thread only; belongs to the page that scrolls, so a page that comes back is where it was left (REQ-BRW-09).
class scroller {
public:
    // The area on the panel, and the height of all that scrolls in it. A place that no longer exists moves to the nearest. The bar
    // stands right of the area.
    void place(const rect& area, float content);

    const rect& area() const { return m_area; }
    float y() const { return m_y.x; } // how far the content is moved up now
    float most() const { return std::max(0.f, m_content - height(m_area)); }
    float page() const { return height(m_area) * 0.9f; } // one press of Page Down
    void go(float y);              // moves there
    void jump(float y); // is there at once, without its bar
    void by(float dy) { go(m_y.to + dy); }
    float bar_seen() const { return m_bar.x; } // 0 to 1
    void show(float top, float bottom); // moves as little as needed to have this part of the content in sight

    bool on_bar(point p) const;
    void grab(point p);
    void drag(point p); // the bar follows the pointer without a movement of its own

    float step(passed t); // as in spring.h

    bool fades = true; // off for what does not stand on the ground
    bool fade_top = true;
    float fade_bottom = measure::scroll_strip;

    // The content is drawn between begin and end, cut to the area. Both ends fade into the ground.
    void begin(painter& p) const;
    void end(painter& p, const paints& c) const;

private:
    rect bar() const;
    void show_bar();

    rect m_area{};
    float m_content = 0;
    spring m_y{0, 15, 0.1f}, m_bar{0, 12};
    float m_seen = 0; // seconds until the bar goes
    float m_grab_y = 0, m_grab_at = 0;
};

} // namespace segno
