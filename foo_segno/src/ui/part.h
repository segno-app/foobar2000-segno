#pragma once

#include "draw/painter.h"
#include "draw/spring.h"
#include "ui/menu.h"
#include "ui/spoken.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace segno {

// A press of the left button. twice: the second one of a double click.
struct mouse_press {
    mouse_press(bool twice = false, bool ctrl = false, bool shift = false) : twice(twice), ctrl(ctrl), shift(shift) {}
    bool twice, ctrl, shift;
};

struct key_press {
    unsigned code; // VK_…
    bool ctrl = false, alt = false, shift = false;
    bool again = false; // it is held
    bool plain() const { return !ctrl && !alt && !shift; }
};

// What Windows' tooltip says, and for which place. Without words there is none.
struct hint {
    std::wstring words;
    rect of{};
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
    virtual void menu_opened() {} // hover() comes again when it has closed
    virtual bool press(point, mouse_press) { return false; }
    virtual void drag(point) {}
    virtual void release(point) {}
    virtual void cancel() {}
    virtual void wheel(float /*notches, up is positive*/) {}
    // For what is at this place, or, without one, for what has the keyboard (FB-UI-05).
    virtual menu menu_at(std::optional<point>) { return {}; }

    virtual bool resizing() const { return false; } // the mouse on it needs the shape for changing a width
    // For what the mouse is on: the name of a button with only a sign, or what a click does. A text that is cut has its own already
    // (painter::cut_text).
    virtual hint tip() const { return {}; }

    // The keyboard. A part has a number of stops for the Tab key; focus() says which one has the keyboard, or -1. A list overrides
    // it to scroll that one into view, and calls this one too. A click takes the keyboard from all stops; a part that wants it then,
    // like a list of songs, sets its stop in press(). When the stops get fewer, the last one that is left has the keyboard.
    virtual int stops() const { return 0; }
    virtual int first_stop() const { return 0; } // the one for the keyboard when a page has been opened with it
    virtual void focus(int stop) { m_stop = stop; }
    virtual int focused() const { return std::min(m_stop, stops() - 1); }
    virtual rect focus_place() const { return m_area; } // what has to be in sight for it
    virtual void show_ring(bool on) { m_ring = on; } // off while the window does not have the keyboard
    virtual bool key(const key_press&) { return false; } // true: used

    // A screen reader (FB-UI-06). It is told of every stop what it is, and of a list also its rows: without a row, or with -1, the stop
    // itself is meant. What it does with them is what mouse and keyboard can do too.
    virtual std::wstring name() const { return {}; } // of all of it, where it is more than its stops
    virtual spoken told(int /*stop*/, int /*row*/ = -1) const { return {}; }
    virtual void said(std::vector<said_words>& /*all*/) const {}
    virtual void use(int /*stop*/, int /*row*/ = -1) {}            // as a click, or Enter on a row
    virtual void choose(int /*stop*/, int /*row*/) {}              // the row gets the keyboard, once its list has it
    virtual void set(int /*stop*/, double /*value*/) {}            // of a slider
    int number() const { return m_number; }                        // no other part had it or gets it

    // For post_box::post(): what arrives for a part that is gone by then is dropped.
    std::weak_ptr<const void> alive() const { return m_alive; }

protected:
    int stop() const { return m_ring ? part::focused() : -1; } // the one to draw the ring round

private:
    rect m_area{};
    int m_stop = -1;
    bool m_ring = true;
    static inline int s_parts = 0;
    const int m_number = ++s_parts;
    std::shared_ptr<const void> m_alive = std::make_shared<char>();
};

} // namespace segno
