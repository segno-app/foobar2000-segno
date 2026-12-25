#include "bench.h"
#include "list_page.h"
#include "look/measures.h"
#include "sheet.h"

using namespace segno;

// A page that counts how many of its kind there are.
struct counted_page : page {
    static inline int alive = 0;
    counted_page() { ++alive; }
    ~counted_page() override { --alive; }
    void draw(painter&, const paints&) override {}
};

TEST(stack_same_page, "REQ-BRW-09: Back and Forward bring the same page back, scrolled as it was left") {
    page_stack s(std::make_unique<list_page>(), section::home);
    auto& first = static_cast<list_page&>(s.top());
    first.place({0, 0, 300, 400});
    first.wheel(-1);
    first.step(at_once);
    const float left_at = first.scroll.y();
    CHECK(left_at > 0);

    s.open(std::make_unique<list_page>(), section::albums);
    CHECK(&s.top() != &first && s.from() == section::albums);
    s.top().place({0, 0, 300, 400});
    s.go(-1);
    CHECK(&s.top() == &first && s.from() == section::home);
    first.place({0, 0, 300, 400});
    CHECK(first.scroll.y() == left_at);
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

constexpr float queue_from = 1400 - measure::queue;
constexpr point show_queue_button{1360, 24}, player_cover{52, 868}, back_button{40, 24};

TEST(frame_drag, "FB-UI-04: the queue's edge can be dragged between its limits, and the width is remembered when it is let go") {
    bench b({.queue_open = true});
    b.f.pointer(point{queue_from, 400});
    CHECK(b.f.resizing());
    b.f.press({queue_from, 400}, false);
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
    bench b({.queue_open = true, .queue_width = 480});
    b.f.resize(1040, 700); // 400 at most
    b.f.press({640, 400}, false);
    b.f.pointer(point{641, 400}); // the hand shakes
    b.f.release({641, 400});
    CHECK(b.times == 0);
    b.f.resize(900, 700); // no room to move
    b.f.press({640, 400}, false);
    b.f.release({700, 400});
    CHECK(b.remembered.queue_width == 0 || b.remembered.queue_width == 480); // as it was chosen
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
    bench b({.queue_open = true});
    b.f.press({queue_from, 400}, false);
    b.f.pointer(point{1020, 400});
    b.f.cancel_press();
    CHECK(b.remembered.queue_width == 380);
    b.f.pointer(point{900, 400});
    CHECK(b.remembered.queue_width == 380 && !b.f.resizing());
}

TEST(frame_queue_button, "FB-UI-04: Show Queue opens and closes the queue, and that is remembered") {
    bench b;
    b.click(show_queue_button);
    CHECK(b.remembered.queue_open);
    b.click(show_queue_button);
    CHECK(!b.remembered.queue_open && b.times == 2);
}

TEST(frame_press_elsewhere, "A button does nothing when the mouse is let go beside it") {
    bench b;
    b.f.press(show_queue_button, false);
    b.f.release({700, 400});
    CHECK(b.times == 0);
}

TEST(frame_history, "Sections open pages, and Back and Forward lead through them") {
    bench b;
    CHECK(!b.f.can_go(-1));
    b.f.open(section::artists);
    b.f.open(section::artists); // is shown already
    b.click(back_button);
    CHECK(!b.f.can_go(-1) && b.f.can_go(1));
    CHECK(b.f.command({VK_RIGHT, false, true}) && b.f.can_go(-1));
}

TEST(frame_now_playing, "Now Playing lies over the page: Esc and Back close it and the page stays") {
    bench b;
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

TEST(frame_now_playing_queue, "The key for the queue closes Now Playing and shows the queue beside the page") {
    bench b;
    b.f.show_now_playing(true);
    b.f.command({'Q', true, true});
    CHECK(b.remembered.queue_open);
    CHECK(!b.f.key({VK_ESCAPE}));
}

TEST(frame_narrow, "REQ-QUE-01: a queue that lies over the page is the first that Esc closes") {
    bench b({.queue_open = true});
    CHECK(!b.f.key({VK_ESCAPE}));
    b.f.resize(900, 700);
    CHECK(!b.f.key({VK_ESCAPE}));
    b.f.resize(899, 700);
    CHECK(b.f.key({VK_ESCAPE}));
    CHECK(!b.remembered.queue_open && b.times == 1);
}

TEST(frame_keys, "FB-UI-06: Space works what Tab chose, and stays foobar2000's after a click") {
    bench b;
    b.click(show_queue_button);
    CHECK(b.times == 1 && !b.f.key({VK_SPACE}));
    for (int i = 0; i < 4; ++i) b.f.tab(false); // from what was clicked on: the menu, DJ, Queues, Show Queue
    CHECK(b.f.key({VK_SPACE}) && b.times == 2);
    CHECK(!b.f.key({VK_SPACE, true})); // Ctrl+Space is not the button's
}

TEST(frame_tab_out, "FB-UI-06: Tab leaves the panel after its last stop and comes in at the first") {
    bench b;
    int stops = 0;
    while (b.f.tab(false)) ++stops;
    // Back, three sections, the search, the menu, DJ, Queues, Show Queue; the large cover, two shelves with arrows, one that fits, the playlists; the song,
    // five buttons, the waveform, Play On, the volume.
    CHECK(stops == 9 + 9 + 9);
    CHECK(b.f.tab(false) && b.f.tab(false) && b.f.key({VK_RETURN})); // Home is shown already
    CHECK(!b.f.can_go(-1));
    CHECK(b.f.tab(false) && b.f.key({VK_RETURN}) && b.f.can_go(-1));
}

static void tabs(frame& f, int n) {
    for (int i = 0; i < n; ++i) f.tab(false);
}

TEST(frame_nothing_plays, "FB-UI-06: a link or the stars that have the keyboard in Now Playing do nothing once nothing plays") {
    for (const int stop : {3, 4, 5}) { // after closing and the cover: artist, album, stars
        bench b;
        sheet s(1400, 900);
        b.p.use(s.dc.Get());
        b.f.show_now_playing(true);
        tabs(b.f, stop);
        b.segno.now = {};
        b.segno.tell(change::live);
        b.settle();
        b.segno.done.clear();
        s.draw([&] { b.f.draw(); });
        for (const unsigned key : {VK_RETURN, VK_RIGHT, VK_LEFT}) b.f.key({key});
        b.settle();
        CHECK(b.segno.count("rate") == 0 && b.segno.count("album ") == 0 && b.segno.count("artist ") == 0);
    }
}

TEST(frame_enter_opens, "Design guide §10, FB-UI-06: Enter on a cover brings the keyboard to the album's Play, and on an artist to theirs, which waits for the albums") {
    bench b;
    b.segno.press(service::button::pause);
    tabs(b.f, 10); // the large cover
    b.f.key({VK_RETURN});
    CHECK(b.segno.count("album ") == 1);
    b.settle(); // now the artist is a link before Play
    b.f.key({VK_RETURN});
    CHECK(b.segno.count("play ") == 1);
    b.f.tab(true);
    b.f.key({VK_RETURN});
    b.f.key({VK_RETURN}); // nothing is there yet
    const auto on_page = [&] { return b.segno.count("artist ") == 1 && b.segno.count("play artist") == 0 && b.segno.now.state == live::state::playing; };
    CHECK(on_page());
    b.settle();
    CHECK(on_page());
    b.f.key({VK_RETURN}); // their album plays
    CHECK(b.segno.now.state == live::state::paused);

    bench clicked;
    clicked.click({100, 200});
    clicked.settle();
    CHECK(clicked.segno.count("album ") == 1 && !clicked.f.key({VK_RETURN}));
}

TEST(frame_signed_out_keys, "FB-SES-01: a sign-out while the page has the keyboard brings it to the sign-in page") {
    bench b;
    tabs(b.f, 8);
    b.segno.sign_out();
    b.settle();
    CHECK(!b.f.key({VK_RETURN}) && b.f.tab(false) && b.f.tab(false) && b.f.tab(false) && b.f.tab(false)); // name, password, Sign in, the menu
    CHECK(b.f.key({VK_RETURN}));
    b.settle();
    CHECK(b.segno.count("menu") == 1);
}

TEST(tips, "Design guide §8: a button with only a sign has a tooltip with its keys, a cover's Play says what it does, and a text has one while it is cut") {
    bench b;
    sheet s(1400, 900);
    b.p.use(s.dc.Get());
    const auto tip_at = [&](point at) {
        b.f.pointer(at);
        b.f.step({1, true});
        b.f.step(at_once);
        s.draw([&] { b.f.draw(); });
        const hint now = b.f.tip();
        CHECK(now.words.empty() || inside(now.of, at));
        return now.words;
    };
    CHECK(tip_at(show_queue_button) == L"Queue (Ctrl+Alt+Q)");
    CHECK(tip_at(back_button).empty()); // it cannot be used now
    CHECK(tip_at({700, 400}).empty());
    CHECK(tip_at({60, 860}) == L"Show Now Playing (Ctrl+Alt+N)" && tip_at({120, 860}).empty());
    b.segno.now.now->title = L"A title that is much too long for its place beside the cover";
    CHECK(tip_at({120, 860}) == b.segno.now.now->title);
    b.f.wheel(-1); // its place is the one on the panel, also when the page has scrolled
    int plays = 0;
    for (float y = 60; y < 600; y += 10) plays += tip_at({60, y}) == L"Play";
    CHECK(plays > 1);
    b.segno.now.elsewhere = L"A device with a name that is much too long for its place";
    b.segno.tell(change::live);
    b.settle();
    CHECK(tip_at({1300, 868}) == L"Play on: " + b.segno.now.elsewhere + L", playing");
    CHECK(tip_at({}).empty());
}

TEST(frame_edge_keys, "FB-UI-04, FB-UI-06: the arrow keys move the queue's edge") {
    bench b({.queue_open = true});
    b.f.press({1200, 400}, false); // in the queue; the edge comes before it
    b.f.release({1200, 400});
    CHECK(b.f.tab(true) && b.f.key({VK_LEFT}));
    CHECK(b.remembered.queue_width == measure::queue + measure::queue_edge_step);
}

TEST(frame_signed_out, "Without a sign-in there is only the sign-in page") {
    bench b({.queue_open = true}, false);
    b.f.show_now_playing(true);
    b.f.command({'Q', true, true});
    b.click(show_queue_button);
    CHECK(b.times == 0 && !b.f.key({VK_ESCAPE}));
}

TEST(frame_rests, "FB-Q-01: a frame on which nothing moves asks for no step") {
    bench b;
    const float next = b.f.step({0.01f}); // only the time that goes on
    CHECK(next > 0 && next <= 1.01f);
    b.segno.press(service::button::pause);
    b.settle();
    CHECK(b.f.step({0.01f}) == never);
    b.f.pointer(show_queue_button);
    CHECK(b.f.step({0.01f}) == 0);
    for (int i = 0; i < 300; ++i) b.f.step({0.01f});
    CHECK(b.f.step({0.01f}) == never);
}
