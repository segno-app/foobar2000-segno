#include "bench.h"
#include "sheet.h"
#include "ui/shelf.h"

using namespace segno;

namespace {

std::vector<tile> named(int n) {
    std::vector<tile> all;
    for (int i = 0; i < n; ++i) all.push_back({.name = L"Artist " + std::to_wstring(i), .line = L"3 albums", .other_id = "artist-" + std::to_string(i), .round = true});
    return all;
}

struct rows_bench : bench {
    std::vector<size_t> opened;
    tiles list{f.tools(), {.of = tiles::look::kind::list, .name = L"All artists"}, {.open = [this](size_t i) { opened.push_back(i); }}};
    rows_bench() { list.show(named(9), {{0, L"A"}, {4, L"B"}, {5, L"C"}}); }
    rect place(int i) const { return list.told(0, i).at; }
};

} // namespace

TEST(artist_rows, "FB-UI-13: all artists stand in rows of 52, in up to three columns of at least 250, under their letters") {
    rows_bench b;
    for (const auto& [wide, columns] : {std::pair(1336.f, 3), std::pair(836.f, 3), std::pair(576.f, 2), std::pair(300.f, 1)}) {
        const float high = b.list.lay(32, 100, wide);
        CHECK(b.place(columns - 1).right == 32 + wide && b.place(columns - 1).top == b.place(0).top && b.place(columns).top == b.place(0).top + 52);
        CHECK(width(b.place(0)) >= 250 && height(b.place(0)) == 52);
        CHECK(near_to(b.place(4).top, b.place(3).bottom + 14 + 24 + 6) && b.place(4).left == 32); // another letter begins a row
        CHECK(near_to(100 + high, b.place(8).bottom));
    }
}

TEST(artist_rows_used, "FB-UI-13, FB-UI-06: a click anywhere on an artist's row opens the artist, a letter does nothing, and the arrow keys go over the letters") {
    rows_bench b;
    b.list.lay(32, 100, 836);
    const auto click = [&](point at) { b.list.hover(at), b.list.press(at, {}), b.list.release(at); };
    click({32 + 2 * 268 + 16 - 5, 100 + 24 + 6 + 26}); // the end of the second one: three columns of 268
    click({40, b.place(4).top - 15});
    CHECK(b.opened == std::vector<size_t>{1});
    b.list.focus(0);
    b.list.key({VK_DOWN});
    CHECK(b.list.told(0).row == 3);
    b.list.key({VK_DOWN}), b.list.key({VK_DOWN});
    CHECK(b.list.told(0).row == 5);
    b.list.key({VK_RETURN});
    CHECK(b.opened.back() == 5);
}

TEST(artist_letters, "FB-UI-13: the line after a letter ends where the rows end") {
    rows_bench b;
    sheet s(700, 300);
    b.p.use(s.dc.Get());
    b.list.lay(32, 20, 576);
    s.draw([&] { b.list.draw(b.p, neutral_paints(false)); });
    const auto lit = [&](int x) { return s.red(x, 32) > s.red(690, 32); };
    CHECK(lit(100) && lit(606) && !lit(610) && !lit(52)); // from beside the letter to the edge
}

TEST(artist_circles, "FB-UI-13: the circles of the artists played last keep their size, and the gaps fill the width") {
    bench b;
    tiles circles(b.f.tools(), {.of = tiles::look::kind::circles, .gap = 20, .most = 92, .words = 1, .rows = 1}, {.open = [](size_t) {}});
    circles.show(named(24));
    for (const float wide : {1336.f, 836.f, 576.f}) {
        circles.lay(32, 0, wide);
        const int n = circles.told(0).rows;
        const auto at = [&](int i) { return circles.told(0, i).at; };
        CHECK(n == static_cast<int>((wide + 20) / 112) && width(at(0)) == 92 && height(at(0)) == 92);
        CHECK(at(0).left == 32 && near_to(at(n - 1).right, 32 + wide) && at(1).left - at(0).right >= 20);
    }
}

TEST(artist_plates, "FB-UI-13: all of the plate under the mouse answers it, that of a row and that round a circle and its name") {
    rows_bench b;
    b.list.lay(32, 100, 836);
    const auto click = [](tiles& t, point at) { t.hover(at), t.press(at, {}), t.release(at); };
    const rect first = b.place(0), second = b.place(1);
    click(b.list, {first.left - 6, first.top + 20});
    click(b.list, {first.right + 6, first.top + 20});
    click(b.list, {second.left - 6, first.top + 20});
    CHECK((b.opened == std::vector<size_t>{0, 0, 1}));
    click(b.list, {first.right + 8, first.top + 20}); // between two plates
    CHECK(b.opened.size() == 3);

    int opened = 0;
    shelf circles(b.f.tools(), L"Recently played", {.of = tiles::look::kind::circles, .gap = 20, .most = 92, .words = 1, .rows = 1}, {.open = [&](size_t) { ++opened; }});
    circles.covers().show(named(24));
    circles.lay(32, 0, 836);
    const rect circle = circles.covers().told(0, 0).at;
    sheet s(900, 240);
    b.p.use(s.dc.Get());
    const auto lit = [&](float x, float y) {
        s.draw([&] { circles.draw(b.p, neutral_paints(false)); });
        return s.red(static_cast<int>(x), static_cast<int>(y)) > s.red(4, 200);
    };
    const point corner{circle.left - 2, circle.top + 8}, foot{centre(circle).x, circle.bottom + 30};
    CHECK(circle.left == 32 && !lit(corner.x, corner.y));
    circles.hover(corner), circles.step(at_once);
    CHECK(lit(corner.x, corner.y) && lit(foot.x, foot.y));
    circles.press(corner, {}), circles.release(corner);
    circles.press(foot, {}), circles.release(foot);
    CHECK(opened == 2);
    circles.hover({}), circles.step(at_once);
    CHECK(!lit(corner.x, corner.y));
    b.p.use(nullptr);
}

TEST(artist_picture_sizes, "Design guide §4: artists in rows have pictures of 192, and the larger circles the one that their page opens with") {
    bench b;
    sheet s(200, 200);
    b.p.use(s.dc.Get());
    const auto asked = [&](float side) {
        b.segno.done.clear();
        s.draw([&] { draw_picture(b.p, neutral_paints(false), {0, 0, side, side}, b.f.tools().covers, {.cover = {"green"}, .round = true}); });
        return b.segno.done;
    };
    CHECK(asked(40) == std::vector<std::string>{"cover green 192"} && asked(92) == std::vector<std::string>{"cover green 472"});
    b.p.use(nullptr);
}
