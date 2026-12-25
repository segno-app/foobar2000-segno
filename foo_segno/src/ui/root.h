#pragma once

#include "ui/part.h"

#include <span>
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
    virtual const paints& colours() const = 0; // where they are on their way to, for what stands outside of the panel: its caption and its menus
    virtual void windows_colours_changed() = 0; // high contrast, the light mode, or one of the component's settings

    caption_colours caption() const { return caption_of(colours()); }
    bool carries() const { return m_carries; } // see carry()
    void pointer(std::optional<point> at); // nothing: the mouse has left
    void menu_open(bool is); // the mouse is the menu's until it closes
    void press(point at, mouse_press c);
    void release(point at);
    void cancel_press();
    void wheel(float notches);
    // For what is at this place, or, without one, for what has the keyboard: then `at` gets the place to open it at.
    menu menu_at(std::optional<point>& at);
    bool resizing() const; // the mouse needs the shape for changing a width
    hint tip() const;      // for where the mouse is, after draw()

    void keyboard(bool here); // the window has it, or not: the place stays, only its ring goes
    void enter(bool back);    // Tab brings the keyboard in from outside
    bool tab(bool back);      // to the next stop; false: there is none, the keyboard may leave the panel
    virtual bool key(const key_press& k);              // for what has the keyboard; true: used
    virtual bool command(const key_press&) { return false; } // the panel's own shortcuts, for keys that foobar2000 has no use for
    virtual void go(int /*by*/) {}                     // the mouse's buttons for back, -1, and forward, 1

    // Those that can be used now, in reading order. Where two lie over each other, the later one gets the mouse.
    virtual std::vector<part*> parts() = 0;
    // For a screen reader, as in part.h.
    struct spot {
        part* of = nullptr;
        int stop = -1, row = -1;
    };
    spot told_at(point at);
    virtual std::vector<said_words> said(); // also under what lies over it for a while: that does not make them new
    part* with_keyboard() const { return m_keyboard && has_keyboard() ? m_focused : nullptr; }
    void go_to(part& to, int stop, int row);
    void use(part& of, int stop, int row); // with the keyboard, so that it goes along to what opens

protected:
    bool give(part& to, const key_press& k); // true: used. When it has chosen another row, the mouse is on nothing until it moves
    virtual part* find(point at);
    virtual bool keeps_keyboard() const { return false; } // Tab goes round in what there is

    // Around everything that changes which parts there are: nothing is told to a part that is not shown any more. If that
    // one has the keyboard, it goes to the first stop of `front`, as soon as that has any. What was shown must still exist then.
    void let_go();
    void take_up(part& front);
    void set_focus(part* to, int stop);
    // From now on the mouse carries something through the panel, and no part gets it: carried() says where it is, put_down() where it was let
    // go, or without a place that it was taken away.
    void carry();
    virtual void carried(point) {}
    virtual void put_down(std::optional<point>) {}
    virtual void pressed() {} // the mouse has been pressed on what m_used says, which hears of it afterwards
    void go_into(part& to); // its first stop has the keyboard, as soon as it has any
    // Something lies over all others for a while. The keyboard, when it is in use, goes there, and afterwards back to where it was.
    void go_over(part& over, bool with_keyboard = false);
    void come_back();
    bool has_keyboard(const part& p) const { return &p == m_focused && has_keyboard(); }

    // What was used last, with mouse, keyboard or menu: from there the next page comes (FB-UI-07).
    struct used_place {
        rect in{};  // the button, the tile, the row
        point at{}; // the middle of it, or of a wide one where the mouse was
    };
    used_place m_used;

    // Time for all of these. A part can move under a mouse that rests, so what the mouse is on is worked out again.
    float step_parts(passed t, std::span<part* const> all);

    painter& m_painter;

private:
    part *m_hovered = nullptr, *m_pressed = nullptr;
    int m_first_press = 0; // the number of the part that the last press was for; that part can be gone
    std::optional<point> m_pointer;
    std::optional<point> m_rests; // where the mouse was when a key chose a row
    void go_to_first();
    void used_at(point at);
    bool has_keyboard() const { return m_focused && m_focused->focused() >= 0; }
    part* m_focused = nullptr; // after a click its stop is -1: Tab goes on from there, but Space stays foobar2000's
    bool m_carries = false, m_menu_open = false;
    bool m_waits = false;      // for the first stop of m_focused, which has none yet
    part* m_under = nullptr;   // what had the keyboard before go_over(); it can be gone meanwhile
    int m_under_stop = -1;
    bool m_keyboard = true;
};

} // namespace segno
