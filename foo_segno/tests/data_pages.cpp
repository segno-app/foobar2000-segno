#include "bench.h"
#include "list_page.h"

#include <stdexcept>
#include <thread>

using namespace segno;

TEST(box_from_thread, "What another thread posts runs only when the UI thread takes it, in order") {
    int rings = 0;
    std::vector<int> got;
    std::thread::id ran;
    const auto here = std::make_shared<int>();
    post_box box([&] { ++rings; });
    std::thread([&] {
        for (int i = 0; i < 3; ++i) box.post(here, [&, i] { got.push_back(i), ran = std::this_thread::get_id(); });
    }).join();
    CHECK(rings == 3 && got.empty());
    box.deliver();
    CHECK((got == std::vector{0, 1, 2}) && ran == std::this_thread::get_id());
}

TEST(box_page_gone, "What arrives for a page that is gone is dropped") {
    int got = 0;
    post_box box([] {});
    auto kept = std::make_unique<list_page>(), gone = std::make_unique<list_page>();
    box.post(kept->alive(), [&] { ++got; });
    box.post(gone->alive(), [&] { got += 10; });
    gone.reset();
    box.deliver();
    CHECK(got == 1);
}

TEST(box_closed, "A closed box rings no more, and lets go of what it holds") {
    int rings = 0;
    const auto here = std::make_shared<int>();
    auto held = std::make_shared<int>();
    post_box box([&] { ++rings; });
    box.post(here, [held] {});
    box.close();
    CHECK(held.use_count() == 1);
    box.post(here, [&] { rings = 100; });
    box.deliver();
    CHECK(rings == 1);
}

TEST(box_throws, "A letter that throws does not take the next one with it") {
    int got = 0;
    const auto here = std::make_shared<int>();
    post_box box([] {});
    box.post(here, [] { throw std::runtime_error("test"); });
    box.post(here, [&] { ++got; });
    bool thrown = false;
    try {
        box.deliver();
    } catch (const std::exception&) { thrown = true; }
    box.deliver();
    CHECK(thrown && got == 1);
}

// A frame with an album's page opened from Albums.
struct album_frame : bench {
    list_page* list = nullptr;
    album_frame() {
        f.open(section::albums);
        auto made = std::make_unique<list_page>();
        list = made.get();
        f.tools().open(std::move(made));
        f.step(at_once);
    }
    point albums() const { // the middle of its word in the top bar
        const std::vector words{p.text_width(type::strong, L"Home"), p.text_width(type::strong, L"Artists"), p.text_width(type::strong, L"Albums")};
        return centre(lay_out_bar({0, 0, 1400, 48}, words).sections[2]);
    }
};

TEST(album_from_section, "A click on Albums leads from an album's page to all albums, and Back to the album") {
    album_frame a;
    const auto on_list = [&] { a.f.pointer(point{500, 300}); return a.list->pointed >= 0; };
    CHECK(on_list());
    a.click(a.albums());
    CHECK(!on_list() && !a.f.can_go(1));
    a.click(a.albums()); // it is shown already
    a.f.go(-1);
    CHECK(on_list());
}

TEST(album_from_now_playing, "A page that is opened from Now Playing is seen") {
    album_frame a;
    a.f.show_now_playing(true);
    a.f.tools().open(std::make_unique<list_page>());
    CHECK(!a.f.key({VK_ESCAPE})); // nothing lies over it
}

TEST(row_in_sight, "FB-UI-06: the row that gets the keyboard scrolls into sight") {
    album_frame a;
    a.click({500, 100});
    for (int i = 0; i < 25; ++i) a.f.tab(false);
    a.f.step(at_once);
    CHECK(a.list->scroll.y() == 25 * list_page::row - height(a.list->area()));
    a.f.tab(true);
    a.f.step(at_once);
    CHECK(a.list->scroll.y() == 25 * list_page::row - height(a.list->area())); // was in sight already
}

TEST(hover_after_scroll, "The row under a mouse that rests is worked out again while the list scrolls, with movements and without") {
    album_frame a;
    a.f.pointer(point{500, 68}); // the first row
    CHECK(a.list->pointed == 0);
    a.f.wheel(-1);
    a.f.step(at_once);
    CHECK(a.list->pointed == 3);
    a.f.wheel(-1);
    for (int i = 0; i < 300 && a.f.step({0.01f}) == 0; ++i) {}
    CHECK(a.list->pointed == 6);
}

TEST(page_opened_by_press, "A page that opens another one by a press gets no drag and no release after it, and the new one has the mouse") {
    album_frame a;
    auto made = std::make_unique<list_page>();
    list_page* const next = made.get();
    a.list->on_press = [&] { a.f.tools().open(std::move(made)); };
    a.f.press({500, 300}, false);
    a.f.pointer(point{500, 380});
    CHECK(next->pointed == 8);
    a.f.release({500, 380});
    CHECK(a.list->after_press == 0);
}

TEST(double_click_opens, "REQ-P-05: the second press of a double click does nothing to what the first one opened, and the next click does") {
    album_frame a;
    auto made = std::make_unique<list_page>();
    list_page* const next = made.get();
    int pressed = 0;
    next->on_press = [&] { ++pressed; };
    a.list->on_press = [&] { if (made) a.f.tools().open(std::move(made)); };
    const auto click = [&](bool twice) { a.f.press({500, 300}, twice), a.f.release({500, 300}); };
    click(false);
    click(true);
    CHECK(!made && pressed == 0);
    click(false);
    click(true); // both on the new one
    CHECK(pressed == 2);
}

TEST(focus_to_new_page, "FB-UI-06: after the keyboard opened a page it is on that page's first stop") {
    album_frame a;
    a.click({500, 100});
    a.f.tab(false);
    CHECK(a.list->stop() == 0);
    auto made = std::make_unique<list_page>();
    const auto* const next = made.get();
    a.f.tools().open(std::move(made));
    CHECK(next->stop() == 0 && a.list->stop() == -1);
    a.f.go(-1);
    CHECK(a.list->stop() == 0);
    a.f.go(-1); // all albums: the first of the orders, which is chosen already
    CHECK(a.f.key({VK_RETURN}) && a.times == 0);
}

TEST(focus_kept, "FB-UI-06: a window that loses the keyboard and gets it back has it at the same place") {
    album_frame a;
    a.f.enter(false);
    a.f.tab(false); // Home
    a.f.keyboard(false);
    a.f.keyboard(true);
    a.f.tab(false);
    a.f.tab(false); // Albums
    CHECK(a.f.key({VK_RETURN}));
    a.f.pointer(point{500, 300});
    CHECK(a.list->pointed < 0); // all albums are shown
    a.f.go(-1);
    a.click({500, 100});
    a.f.tab(false);
    a.f.keyboard(false);
    CHECK(a.list->stop() == -1); // no ring
    a.f.keyboard(true);
    CHECK(a.list->stop() == 0);
}
