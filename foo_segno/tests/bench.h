#pragma once

#include "stand_in.h"
#include "look/measures.h"
#include "test.h"
#include "ui/frame.h"

constexpr segno::passed at_once{0, true};

// A frame on the stand-in, without a window; with a graphics device only where a test draws.
struct bench {
    segno::painter p;
    stand_in segno;
    std::shared_ptr<segno::post_box> box = std::make_shared<segno::post_box>([] {});
    segno::frame_memory remembered;
    int times = 0;
    bool light = false; // Windows' mode for apps
    segno::frame f;

    explicit bench(segno::frame_memory m = {}, bool signed_in = true, float w = 1400, float h = 900, int albums = 27)
        : segno(albums, signed_in), f(p, segno, box, {.memory = m, .remember = [this](const segno::frame_memory& now) { remembered = now, ++times; }, .light = [this] { return light; }}) {
        f.resize(w, h);
        settle();
    }
    // Lets answers arrive, and what they ask for.
    void settle() {
        for (int i = 0; i < 5; ++i) pass(0.03f);
    }
    void pass(float seconds) {
        segno.pass(seconds);
        box->deliver();
        f.step({seconds, true});
    }
    void click(segno::point at) { f.press(at, false), f.release(at), f.step(at_once); }
};

// The queue is ten songs of one album under a heading, the fourth plays, and then eight of another.
struct queue_bench : bench {
    static constexpr float top = 48 + segno::measure::queue_top + segno::measure::queue_title_line, left = 1200;
    queue_bench() : bench({.queue_open = true}) {
        segno.jump(0); // so that nothing is scrolled
        settle();
        segno.done.clear();
    }
    static segno::point heading() { return {left, top + segno::measure::queue_album_above + 20}; }
    static segno::point row(int n) { return {left, top + segno::measure::queue_album + segno::measure::queue_album_above + (static_cast<float>(n) + 0.5f) * segno::measure::queue_row}; }
    segno::menu at(segno::point there) {
        std::optional<segno::point> place = there;
        return f.menu_at(place);
    }
};
