#pragma once

#include "stand_in.h"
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
    segno::frame f;

    explicit bench(segno::frame_memory m = {}, bool signed_in = true, float w = 1400, float h = 900, int albums = 27)
        : segno(albums, signed_in), f(p, segno, box, nullptr, m, [this](const segno::frame_memory& now) { remembered = now, ++times; }) {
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
