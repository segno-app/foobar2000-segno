#pragma once

#include "draw/scroller.h"
#include "ui/page.h"

#include <functional>

// A page as pages with data are: a list of rows that scrolls, with colours of its own.
struct list_page : segno::page {
    static constexpr float row = 40;
    static constexpr int rows = 30;
    segno::scroller scroll;
    segno::cover_id own; // whose colours it has
    segno::colour painted; // the accent of the last drawing
    int pointed = -1;
    int recoloured = 0; // told that Windows' colours changed
    std::function<void()> on_press; // a page that uses its presses
    int after_press = 0;            // drags and releases that came
    using part::stop;

    segno::cover_id coloured_by() const override { return own; }
    void place(const segno::rect& r) override {
        part::place(r);
        scroll.place(r, row * rows);
    }
    float step(segno::passed t) override { return scroll.step(t); }
    void draw(segno::painter&, const segno::paints& c) override { painted = c.accent; }
    void hover(std::optional<segno::point> at) override { pointed = at ? static_cast<int>((at->y - area().top + scroll.y()) / row) : -1; }
    bool press(segno::point, segno::mouse_press) override {
        if (on_press) on_press();
        return on_press != nullptr;
    }
    void drag(segno::point) override { ++after_press; }
    void release(segno::point) override { ++after_press; }
    void wheel(float notches) override { scroll.by(-notches * row * 3); }
    int stops() const override { return rows; } // its rows are no parts, so the keyboard is its own matter
    int focused() const override { return part::focused(); }
    void show_ring(bool on) override { part::show_ring(on); }
    void focus(int stop) override {
        part::focus(stop);
        if (stop >= 0) scroll.show(static_cast<float>(stop) * row, static_cast<float>(stop + 1) * row);
    }
};
