#include "look/measures.h"
#include "test.h"
#include "ui/focus_order.h"
#include "ui/frame_layout.h"

#include <array>

using namespace segno;

TEST(queue_limits, "FB-UI-04: the queue's width stays between its limits, and the page beside it keeps its least width") {
    CHECK(queue_width(0, 1920) == 340);
    CHECK(queue_width(400, 1920) == 400);
    CHECK(queue_width(100, 1920) == 260);
    CHECK(queue_width(900, 1920) == 480);
    CHECK(queue_width(480, 1000) == 360);
    CHECK(queue_width(480, 300) == 260); // the least width wins
}

TEST(queue_beside, "REQ-QUE-01, FB-UI-08: from 900 on the queue stands beside the page, 260 wide there and as wide as usual as soon as the page has its 640") {
    for (float w = 900; w <= 1400; w += 10) {
        const auto l = lay_out(w, 608, queue_width(0, w), 1);
        CHECK(!l.queue_over && l.page.right == l.queue.left && width(l.page) >= 640);
        CHECK(width(l.queue) == std::min(w - 640, 340.f));
    }
    CHECK(lay_out(899, 608, queue_width(0, 899), 1).queue_over);
}

TEST(page_covers, "Design guide §12: the cover of a page is 42 % of its width, at most 400 and at least 200, and gives way to the words beside it") {
    CHECK(measure::page_cover(1400) == 400 && measure::page_cover(836) == 351 && measure::page_cover(620) == 240 && measure::page_cover(576) == 200);
}

TEST(layout_beside, "REQ-QUE-01: in a wide panel the queue stands beside the page, and what is around it keeps its size") {
    const auto l = lay_out(1400, 900, 340, 1);
    CHECK(!l.queue_over);
    CHECK(height(l.top_bar) == 48 && width(l.top_bar) == 1400);
    CHECK(height(l.player_bar) == 64 && l.player_bar.bottom == 900);
    CHECK(l.page.right == 1060 && l.queue.left == 1060 && l.queue.right == 1400);
    CHECK(l.page.top == 48 && l.page.bottom == 836 && l.queue.bottom == 836);
    CHECK(width(l.queue_edge) == 8 && centre(l.queue_edge).x == 1060);
    CHECK(l.overlay.top == 48 && l.overlay.bottom == 900);
}

TEST(layout_over, "REQ-QUE-01: in a narrow panel the queue lies over the page, which keeps its width") {
    const auto l = lay_out(800, 700, 260, 1);
    CHECK(l.queue_over);
    CHECK(l.page.right == 800 && l.queue.left == 540);
}

TEST(layout_queue_way, "The queue comes in from the panel's edge; closed it leaves the page the whole width") {
    CHECK(lay_out(1400, 900, 340, 0).page.right == 1400);
    CHECK(lay_out(1400, 900, 340, 0).queue.left == 1400);
    CHECK(lay_out(1400, 900, 340, 0.5f).queue.left == 1230);
}

TEST(layout_tiny, "A panel too small for everything gives no place a negative size") {
    for (const auto& [w, h] : {std::pair{1.f, 1.f}, {100.f, 60.f}, {200.f, 100.f}}) {
        const auto l = lay_out(w, h, queue_width(0, w), 1);
        for (const auto& r : {l.top_bar, l.page, l.queue, l.queue_edge, l.player_bar, l.overlay}) CHECK(width(r) >= 0 && height(r) >= 0);
    }
}

TEST(bar_places, "The top bar: Back and the sections at the left, the tools at the right, the search in the middle") {
    const std::array<float, 3> words{40, 44, 50.2f};
    const auto l = lay_out_bar({0, 0, 1400, 48}, words);
    CHECK(l.lead.left == 22 && l.lead.top == 6 && width(l.lead) == 36);
    CHECK(l.sections.size() == 3 && l.sections[0].left == 66 && width(l.sections[2]) == 79);
    CHECK(l.sections[1].left == l.sections[0].right);
    CHECK(l.tools.back().right == 1378 && width(l.tools.back()) == 36);
    CHECK(l.tools[2].right == l.tools[3].left - measure::button_gap);
    CHECK(centre(l.search).x == 700 && width(l.search) == 240);
}

TEST(bar_narrow, "The search leaves the middle, then gets narrower, then goes, and covers nothing on its way") {
    const std::array<float, 3> words{40, 44, 50};
    bool aside = false, narrower = false, gone = false;
    for (float w = 1400; w >= 400; w -= 10) {
        const auto l = lay_out_bar({0, 0, w, 48}, words);
        if (width(l.search) == 0) {
            gone = true;
            continue;
        }
        CHECK(!gone);
        CHECK(l.search.left >= l.sections.back().right + measure::search_gap && l.search.right <= l.tools[0].left - measure::search_gap);
        aside |= !near_to(centre(l.search).x, w / 2, 1);
        narrower |= width(l.search) < 240;
    }
    CHECK(aside && narrower && gone);
}

TEST(focus_forward, "FB-UI-06: Tab goes through every stop in reading order, past parts without one, and then out") {
    const int stops[] = {2, 0, 1};
    auto at = next_focus(stops, {}, false);
    CHECK(at == (focus_place{0, 0}));
    CHECK((at = next_focus(stops, at, false)) == (focus_place{0, 1}));
    CHECK((at = next_focus(stops, at, false)) == (focus_place{2, 0}));
    CHECK(!next_focus(stops, at, false));
}

TEST(focus_back, "FB-UI-06: Shift+Tab goes the same way back") {
    const int stops[] = {2, 0, 1, 0};
    auto at = next_focus(stops, {}, true);
    CHECK(at == (focus_place{2, 0}));
    CHECK((at = next_focus(stops, at, true)) == (focus_place{0, 1}));
    CHECK((at = next_focus(stops, at, true)) == (focus_place{0, 0}));
    CHECK(!next_focus(stops, at, true));
}

TEST(focus_from_click, "FB-UI-06: after a click Tab goes on from the part that was clicked") {
    const int stops[] = {2, 0, 1};
    CHECK(next_focus(stops, focus_place{1, -1}, false) == (focus_place{2, 0}));
    CHECK(next_focus(stops, focus_place{1, -1}, true) == (focus_place{0, 1}));
    CHECK(next_focus(stops, focus_place{0, -1}, false) == (focus_place{0, 0}));
}

TEST(focus_none, "FB-UI-06: without any stop the keyboard leaves at once") {
    const int none[] = {0, 0};
    CHECK(!next_focus(none, {}, false) && !next_focus(none, {}, true) && !next_focus({}, {}, false));
}
