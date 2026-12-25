#pragma once

#include "draw/scroller.h"
#include "ui/part.h"

#include <utility>
#include <vector>

namespace segno {

// A part made of parts: it passes on mouse, keyboard and time, draws them, and can scroll them. Its heir owns them and places them
// where they stand while nothing is scrolled.
class composite : public part {
public:
    float step(passed t) override;
    void draw(painter& p, const paints& c) override;
    void hover(std::optional<point> at) override;
    void menu_opened() override {
        if (m_hovered) m_hovered->menu_opened();
    }
    bool press(point at, mouse_press c) override;
    void drag(point at) override;
    void release(point at) override;
    void cancel() override;
    void wheel(float notches) override;
    menu menu_at(std::optional<point> at) override;
    bool resizing() const override;
    hint tip() const override;

    int stops() const override;
    void focus(int stop) override;
    int focused() const override;
    rect focus_place() const override;
    void show_ring(bool on) override;
    bool key(const key_press& k) override; // the part that has the keyboard first, then the keys that scroll

    spoken told(int stop, int row = -1) const override;
    void said(std::vector<said_words>& all) const override;
    void use(int stop, int row = -1) override;
    void choose(int stop, int row) override;
    void set(int stop, double value) override;

protected:
    rect on_panel(const rect& r) const { return {r.left, r.top - m_scroll.y(), r.right, r.bottom - m_scroll.y()}; } // where it is seen
    // In reading order. Not while one of them is being pressed: what replaces them comes with an answer or a change.
    void consist_of(std::vector<part*> parts);
    const std::vector<part*>& parts() const { return m_parts; }
    // What moves with the parts but is none: words, plates. Under them.
    virtual void draw_words(painter&, const paints&) {}
    // Everything scrolls within the area once the content is higher than it.
    scroller m_scroll;

private:
    point inside_point(point at) const { return {at.x, at.y + m_scroll.y()}; }
    std::pair<part*, int> part_of(int stop) const; // and which of its stops it is; no part for -1
    void show_focus();
    void take_focus(part& over); // it has taken the keyboard itself

    std::vector<part*> m_parts;
    part* m_hovered = nullptr;
    part* m_pressed = nullptr;
    part* m_focused = nullptr;
    bool m_on_bar = false, m_ring = true;
};

} // namespace segno