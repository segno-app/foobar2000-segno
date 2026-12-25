#include "draw/scroller.h"
#include "draw/spring.h"
#include "look/measures.h"
#include "test.h"

using namespace segno;

constexpr passed frame_time{1 / 60.f}, at_once{0, true};

// Steps until nothing moves; how many steps it took, or -1 after ten seconds.
template <class T>
static int settle(T& moving) {
    for (int i = 0; i < 600; ++i)
        if (!moving.step(frame_time)) return i;
    return -1;
}

TEST(spring_arrives, "A spring comes to its target, stops there exactly and does not swing past it") {
    spring s(0);
    s.to = 1;
    float most = 0;
    int steps = 0;
    for (; steps < 600 && s.step(frame_time); ++steps) most = std::max(most, s.x);
    CHECK(steps > 5 && steps < 60);
    CHECK(s.x == 1 && s.v == 0);
    CHECK(most <= 1);
}

TEST(spring_swings, "A spring with less damping swings a little past its target, then stops there exactly") {
    spring s(0, 17, 0.002f, 0.8f);
    s.to = 1;
    float most = 0;
    for (int i = 0; i < 240 && s.step({1 / 120.f}); ++i) most = std::max(most, s.x);
    CHECK(most > 1.005f && most < 1.03f && s.x == 1 && s.v == 0);
}

TEST(spring_redirected, "A spring that gets another target on its way keeps its speed") {
    spring s(0);
    s.to = 1;
    for (int i = 0; i < 6; ++i) s.step(frame_time);
    const float x = s.x, v = s.v;
    CHECK(v > 1);
    s.to = 0;
    s.step({frame_time.seconds / 8});
    CHECK(s.x > x); // still going the old way
    CHECK(settle(s) > 0 && s.x == 0);
}

TEST(spring_long_step, "A long step, as after a stall, does not throw a spring off") {
    spring s(0, 30);
    s.to = 1;
    s.step({0.5f});
    CHECK(s.x > 0.9f && s.x <= 1.01f);
}

TEST(spring_at_once, "FB-UI-07: without Windows' animations a spring is there after one step") {
    spring s(0);
    s.to = 5;
    CHECK(!s.step(at_once));
    CHECK(s.x == 5 && s.v == 0);
}

static scroller long_list() {
    scroller s;
    s.place({100, 50, 500, 450}, 1000); // 400 high
    return s;
}

TEST(scroller_ends, "A scroller stops at both ends of its content") {
    auto s = long_list();
    CHECK(s.most() == 600);
    s.by(10000);
    s.step(at_once);
    CHECK(s.y() == 600);
    s.by(-10000);
    s.step(at_once);
    CHECK(s.y() == 0);
}

TEST(scroller_short, "Content that fits does not scroll and has no bar") {
    scroller s;
    s.place({0, 0, 100, 400}, 300);
    s.by(50);
    CHECK(s.step(frame_time) == never);
    CHECK(s.y() == 0);
    CHECK(!s.on_bar({108, 10}));
}

TEST(scroller_content_changes, "What scrolls keeps its place when it grows, and goes to the nearest when that place is gone") {
    auto s = long_list();
    s.go(500);
    s.step(at_once);
    s.place({100, 50, 500, 450}, 2000);
    CHECK(s.y() == 500);
    s.place({100, 50, 500, 450}, 700);
    CHECK(s.y() == 300);
}

TEST(scroller_shows, "Showing a part of the content moves only as far as needed") {
    auto s = long_list();
    s.show(100, 200);
    s.step(at_once);
    CHECK(s.y() == 0);
    s.show(500, 560);
    s.step(at_once);
    CHECK(s.y() == 160);
    s.show(100, 200);
    s.step(at_once);
    CHECK(s.y() == 100);
}

TEST(scroller_bar, "The scroll bar follows the pointer without a delay") {
    auto s = long_list();
    CHECK(s.on_bar({505, 100}) && !s.on_bar({495, 100}) && !s.on_bar({505, 460}));
    s.grab({505, 60});
    s.drag({505, 100}); // 40 of 400 is 100 of 1000
    CHECK(near_to(s.y(), 100));
    s.drag({505, 9000});
    CHECK(s.y() == 600);
}

TEST(scroller_rests, "FB-Q-01: a scroller asks for no step while only its bar waits, then fades it, and asks for none after that") {
    auto s = long_list();
    s.by(120);
    float next = 0;
    for (int i = 0; i < 600 && next == 0; ++i) next = s.step(frame_time);
    CHECK(near_to(s.y(), 120, 0.2f));
    CHECK(next > 0.1f && next < measure::scroll_bar_rest && s.bar_seen() == 1);
    next = s.step({next}); // the whole rest in one step
    CHECK(next == 0 && s.bar_seen() == 1);
    int steps = 0;
    for (; steps < 600 && next == 0; ++steps) next = s.step(frame_time);
    CHECK(next == never && s.bar_seen() == 0 && steps > 10);
}

TEST(scroller_still, "FB-UI-07: without Windows' animations the scroll bar comes and goes at once, but stays as long as ever") {
    auto s = long_list();
    s.by(120);
    const float next = s.step(at_once);
    CHECK(s.y() == 120 && s.bar_seen() == 1);
    CHECK(near_to(next, measure::scroll_bar_rest));
    CHECK(s.step({next, true}) == 0);
    CHECK(s.step(at_once) == never && s.bar_seen() == 0);
}
