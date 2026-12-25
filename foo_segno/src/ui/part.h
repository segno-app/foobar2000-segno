#pragma once

#include "draw/painter.h"

#include <memory>
#include <optional>

namespace segno {

struct key_press {
    unsigned code; // VK_…
    bool ctrl = false, alt = false, shift = false;
    bool plain() const { return !ctrl && !alt && !shift; }
};

// One piece of the panel: a bar, the queue, a whole page. It knows its own place and nothing of what is around it, neither the
// frame nor the window nor foobar2000 (FB-UI-09). What it wants done elsewhere it asks through functions its maker gave it.
//
// UI thread only. The frame owns the bars and the queue as long as it lives, the page stack owns the pages.
class part {
public:
    virtual ~part() = default;

    virtual void place(const rect& area) { m_area = area; } // may come before every step
    const rect& area() const { return m_area; }
    virtual float step(passed) { return never; } // time goes on, or none; the answer is as in spring.h
    virtual void draw(painter&, const paints&) = 0;

    // The mouse. hover: where it is, or nothing when it is elsewhere. A press that is taken belongs to this part until release
    // or cancel, wherever the mouse goes meanwhile.
    virtual void hover(std::optional<point>) {}
    virtual bool press(point, bool /*twice*/) { return false; }
    virtual void drag(point) {}
    virtual void release(point) {}
    virtual void cancel() {}
    virtual void wheel(float /*notches, up is positive*/) {}

    virtual bool resizing() const { return false; } // the mouse on it needs the shape for changing a width

    // The keyboard. A part has a number of stops for the Tab key; focus() says which one has the keyboard, or -1. A list overrides
    // it to scroll that one into view, and calls this one too.
    virtual int stops() const { return 0; }
    virtual void focus(int stop) { m_stop = stop; }
    void show_ring(bool on) { m_ring = on; } // off while the window does not have the keyboard
    virtual bool key(const key_press&) { return false; } // true: used

    // For post_box::post(): what arrives for a part that is gone by then is dropped.
    std::weak_ptr<const void> alive() const { return m_alive; }

protected:
    int stop() const { return m_ring ? m_stop : -1; } // the one to draw the ring round

private:
    rect m_area{};
    int m_stop = -1;
    bool m_ring = true;
    std::shared_ptr<const void> m_alive = std::make_shared<char>();
};

} // namespace segno
