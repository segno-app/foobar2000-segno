#pragma once

#include "ui/part.h"

#include <vector>

namespace segno {

// All that a window shows, made of parts. This class says which part gets mouse and keyboard; an heir says which parts there are,
// where they stand and how they are painted. The frame is one heir; a single part with a ground can be another, as a panel of its
// own (FB-UI-09).
//
// UI thread only; panel_window owns it. It never draws by itself: after anything but step() and draw() the window asks for the
// next frame.
class root {
public:
    explicit root(painter& p) : m_painter(p) {}
    virtual ~root() = default;
    root(const root&) = delete;
    root& operator=(const root&) = delete;

    virtual void resize(float w, float h) = 0;
    virtual float step(passed t) = 0; // the answer is as in spring.h
    virtual void draw() = 0;          // between BeginDraw and EndDraw
    virtual caption_colours caption() const = 0;
    virtual void windows_colours_changed() = 0; // high contrast on or off

    void pointer(std::optional<point> at); // nothing: the mouse has left
    void press(point at, bool twice);
    void release(point at);
    void cancel_press();
    void wheel(float notches);
    bool resizing() const; // the mouse needs the shape for changing a width

    void keyboard(bool here); // the window has it, or not: the place stays, only its ring goes
    void enter(bool back);    // Tab brings the keyboard in from outside
    bool tab(bool back);      // to the next stop; false: there is none, the keyboard may leave the panel
    virtual bool key(const key_press& k);              // for what has the keyboard; true: used
    virtual bool command(const key_press&) { return false; } // the panel's own shortcuts, for keys that foobar2000 has no use for
    virtual void go(int /*by*/) {}                     // the mouse's buttons for back, -1, and forward, 1

protected:
    // Those that can be used now, in reading order. Where two lie over each other, the later one gets the mouse.
    virtual std::vector<part*> parts() = 0;
    virtual part* find(point at);

    // Around everything that changes which parts there are: nothing is told to a part that is not shown any more. If that
    // one has the keyboard, it goes to the first stop from `front` on. What was shown must still exist then.
    void let_go();
    void take_up(part& front);

    // Time for all of these. A part can move under a mouse that rests, so what the mouse is on is worked out again.
    float step_parts(passed t, std::initializer_list<part*> all);

    painter& m_painter;

private:
    void set_focus(part* to, int stop);

    part *m_hovered = nullptr, *m_pressed = nullptr;
    std::optional<point> m_pointer;
    part* m_focused = nullptr; // after a click its stop is -1: Tab goes on from there, but Space stays foobar2000's
    int m_stop = -1;
    bool m_keyboard = true;
};

} // namespace segno
