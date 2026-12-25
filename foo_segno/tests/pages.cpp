#include "look/measures.h"
#include "test.h"
#include "ui/frame.h"

using namespace segno;

constexpr passed at_once{0, true};

// A page that counts how many of its kind there are.
struct counted_page : page {
    static inline int alive = 0;
    counted_page() { ++alive; }
    ~counted_page() override { --alive; }
    void draw(painter&, const paints&) override {}
};

TEST(stack_same_page, "REQ-BRW-09: Back and Forward bring the same page back, scrolled as it was left") {
    page_stack s(std::make_unique<title_page>(L"First"), section::home);
    auto& first = static_cast<title_page&>(s.top());
    first.place({0, 0, 300, 40}); // too low for the title, so it scrolls
    first.wheel(-1);
    first.step(at_once);
    const float left_at = first.scrolled();
    CHECK(left_at > 0);

    s.open(std::make_unique<title_page>(L"Second"), section::albums);
    CHECK(&s.top() != &first && s.from() == section::albums);
    s.top().place({0, 0, 300, 40});
    s.go(-1);
    CHECK(&s.top() == &first && s.from() == section::home);
    first.place({0, 0, 300, 40});
    CHECK(first.scrolled() == left_at);
    CHECK(s.can_go(1) && !s.can_go(-1));
    s.go(1);
    CHECK(s.from() == section::albums && !s.can_go(1));
}

TEST(stack_ends, "Back and Forward do nothing at the ends") {
    page_stack s(std::make_unique<counted_page>(), section::home);
    part* const only = &s.top();
    CHECK(!s.can_go(-1) && !s.can_go(1));
    s.go(1);
    s.go(1);
    s.go(-1);
    CHECK(!s.can_go(-1) && &s.top() == only);
}

TEST(stack_forgets, "Opening a page forgets what Forward led to, and the way back has a limit") {
    {
        page_stack s(std::make_unique<counted_page>(), section::home);
        s.open(std::make_unique<counted_page>(), section::home);
        s.open(std::make_unique<counted_page>(), section::home);
        s.go(-1);
        s.go(-1);
        s.open(std::make_unique<counted_page>(), section::artists);
        CHECK(counted_page::alive == 2 && !s.can_go(1));
        for (int i = 0; i < 100; ++i) s.open(std::make_unique<counted_page>(), section::home);
        CHECK(counted_page::alive == static_cast<int>(page_stack::most) + 1);
        for (size_t i = 0; i < page_stack::most; ++i) s.go(-1);
        CHECK(!s.can_go(-1));
    }
    CHECK(counted_page::alive == 0);
}

// A frame without a window or a graphics device.
struct bare_frame {
    painter p;
    frame_memory remembered;
    int times = 0;
    frame f;
    explicit bare_frame(frame_memory m = {}, bool signed_in = true)
        : f(p, std::make_shared<post_box>([] {}), m, [this](const frame_memory& now) { remembered = now, ++times; }, signed_in) {
        f.resize(1400, 900);
    }
    void click(point at) { f.press(at, false), f.release(at), f.step(at_once); }
};
constexpr point show_queue_button{1360, 24}, player_cover{52, 868}, back_button{40, 24};

TEST(frame_drag, "FB-UI-04: the queue's edge can be dragged between its limits, and the width is remembered when it is let go") {
    bare_frame b({.queue_open = true});
    b.f.pointer(point{1060, 400});
    CHECK(b.f.resizing());
    b.f.press({1060, 400}, false);
    b.f.pointer(point{1000, 400});
    CHECK(b.times == 0);
    b.f.release({1000, 400});
    CHECK(b.remembered.queue_width == 400 && b.times == 1);
    b.f.press({1000, 400}, false);
    b.f.release({100, 400});
    CHECK(b.remembered.queue_width == 480);
    b.f.press({920, 400}, true);
    CHECK(b.remembered.queue_width == 0); // a double click: the usual width
    b.f.pointer(point{500, 400});
    CHECK(!b.f.resizing());
}

TEST(frame_edge_click, "FB-UI-04: a click on the queue's edge changes nothing, also where the queue is narrower than was chosen") {
    bare_frame b({.queue_open = true, .queue_width = 480});
    b.f.resize(900, 700); // 405 at most
    b.f.press({495, 400}, false);
    b.f.pointer(point{496, 400}); // the hand shakes
    b.f.release({496, 400});
    CHECK(b.times == 0);
}

TEST(edge_rest, "FB-UI-07: without Windows' animations the queue's edge still waits before it shows its line") {
    queue_edge edge({});
    edge.place({100, 0, 108, 500});
    edge.hover(point{104, 50});
    CHECK(edge.step(at_once) == measure::queue_edge_rest);
    CHECK(near_to(edge.step({0.1f, true}), measure::queue_edge_rest - 0.1f));
    CHECK(edge.step({0.1f, true}) == 0 && edge.step(at_once) == never);
}

TEST(frame_drag_taken, "A drag that Windows takes away ends where it is") {
    bare_frame b({.queue_open = true});
    b.f.press({1060, 400}, false);
    b.f.pointer(point{1020, 400});
    b.f.cancel_press();
    CHECK(b.remembered.queue_width == 380);
    b.f.pointer(point{900, 400});
    CHECK(b.remembered.queue_width == 380 && !b.f.resizing());
}

TEST(frame_queue_button, "FB-UI-04: Show Queue opens and closes the queue, and that is remembered") {
    bare_frame b;
    b.click(show_queue_button);
    CHECK(b.remembered.queue_open);
    b.click(show_queue_button);
    CHECK(!b.remembered.queue_open && b.times == 2);
}

TEST(frame_press_elsewhere, "A button does nothing when the mouse is let go beside it") {
    bare_frame b;
    b.f.press(show_queue_button, false);
    b.f.release({700, 400});
    CHECK(b.times == 0);
}

TEST(frame_history, "Sections open pages, and Back and Forward lead through them") {
    bare_frame b;
    CHECK(!b.f.can_go(-1));
    b.f.open(section::artists);
    b.f.open(section::artists); // is shown already
    b.click(back_button);
    CHECK(!b.f.can_go(-1) && b.f.can_go(1));
    CHECK(b.f.command({VK_RIGHT, false, true}) && b.f.can_go(-1));
}

TEST(frame_now_playing, "Now Playing lies over the page: Esc and Back close it and the page stays") {
    bare_frame b;
    b.f.open(section::albums);
    b.click(player_cover);
    const auto open = b.f.caption();
    CHECK(b.f.key({VK_ESCAPE}));
    b.f.step(at_once);
    CHECK(b.f.caption() != open);
    CHECK(!b.f.key({VK_ESCAPE})); // nothing is left to close
    b.f.show_now_playing(true);
    b.f.go(-1);
    b.f.step(at_once);
    CHECK(b.f.caption() != open && b.f.can_go(-1));
}

TEST(frame_now_playing_queue, "Show Queue in Now Playing closes it and shows the queue beside the page") {
    bare_frame b;
    b.f.show_now_playing(true);
    b.click(show_queue_button);
    CHECK(b.remembered.queue_open);
    CHECK(!b.f.key({VK_ESCAPE}));
}

TEST(frame_narrow, "REQ-QUE-01: a queue that lies over the page is the first that Esc closes") {
    bare_frame b({.queue_open = true});
    CHECK(!b.f.key({VK_ESCAPE}));
    b.f.resize(900, 700);
    CHECK(b.f.key({VK_ESCAPE}));
    CHECK(!b.remembered.queue_open && b.times == 1);
}

TEST(frame_keys, "FB-UI-06: Space works what Tab chose, and stays foobar2000's after a click") {
    bare_frame b;
    b.click(show_queue_button);
    CHECK(b.times == 1 && !b.f.key({VK_SPACE}));
    for (int i = 0; i < 5; ++i) b.f.tab(false); // Back, three sections, Show Queue
    CHECK(b.f.key({VK_SPACE}) && b.times == 2);
    CHECK(!b.f.key({VK_SPACE, true})); // Ctrl+Space is not the button's
}

TEST(frame_tab_out, "FB-UI-06: Tab leaves the panel after its last stop and comes in at the first") {
    bare_frame b;
    int stops = 0;
    while (b.f.tab(false)) ++stops;
    CHECK(stops == 6); // Back, three sections, Show Queue, the cover
    CHECK(b.f.tab(false) && b.f.tab(false) && b.f.key({VK_RETURN})); // Home is shown already
    CHECK(!b.f.can_go(-1));
    CHECK(b.f.tab(false) && b.f.key({VK_RETURN}) && b.f.can_go(-1));
}

TEST(frame_edge_keys, "FB-UI-04, FB-UI-06: the arrow keys move the queue's edge") {
    bare_frame b({.queue_open = true});
    b.f.press({1200, 400}, false); // in the queue; the edge comes before it
    b.f.release({1200, 400});
    CHECK(b.f.tab(true) && b.f.key({VK_LEFT}));
    CHECK(b.remembered.queue_width == 356);
}

TEST(frame_signed_out, "Without a sign-in there is only the sign-in page") {
    bare_frame b({.queue_open = true}, false);
    CHECK(!b.f.tab(false));
    b.f.show_now_playing(true);
    b.f.command({'Q', true, true});
    b.click(show_queue_button);
    CHECK(b.times == 0 && !b.f.key({VK_ESCAPE}));
}

TEST(frame_rests, "FB-Q-01: a frame on which nothing moves asks for no step") {
    bare_frame b;
    CHECK(b.f.step({0.01f}) == never);
    b.f.pointer(show_queue_button);
    CHECK(b.f.step({0.01f}) == 0);
    for (int i = 0; i < 300; ++i) b.f.step({0.01f});
    CHECK(b.f.step({0.01f}) == never);
}
