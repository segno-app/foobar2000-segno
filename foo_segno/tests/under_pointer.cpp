#include "bench.h"
#include "draw/highlight.h"
#include "sheet.h"
#include "ui/flyout.h"
#include "ui/menu_view.h"
#include "ui/result_tiles.h"

using namespace segno;

namespace {

// Draws and says how light a place is.
struct seen {
    painter& p;
    sheet s;
    std::function<void()> all;
    seen(painter& p, UINT w, UINT h, std::function<void()> draw) : p(p), s(w, h), all(std::move(draw)) { p.use(s.dc.Get()); }
    ~seen() { p.use(nullptr); }
    int operator()(float x, float y) {
        s.draw(all);
        return s.red(static_cast<int>(x), static_cast<int>(y));
    }
};
void go(auto& what, int steps) {
    for (int i = 0; i < steps; ++i) what.step({0.02f, false});
}

} // namespace

TEST(light_glides, "FB-UI-07: the highlight appears in place, glides to the next row with its size, fades where it is, and back in that moment it glides on") {
    highlight h;
    const rect list{100, 200, 400, 800};
    const auto row = [&](float top, float high) { return std::optional(rect{100, 200 + top, 400, 200 + top + high}); };
    CHECK(h.step({0.02f}) == never && h.strength() == 0);
    h.go(row(40, 40), list);
    CHECK(h.place().top == 40 && h.place().right == 300 && h.step({0.02f}) == 0 && h.strength() > 0 && h.strength() < 1);
    go(h, 100);
    CHECK(h.strength() == 1 && h.step({0.02f}) == never);
    h.go(row(80, 60), list), go(h, 3);
    CHECK(h.place().top > 45 && h.place().top < 75 && h.place().bottom > 85 && h.place().bottom < 135 && h.strength() == 1);
    go(h, 100);
    CHECK(h.place().top == 80 && h.place().bottom == 140);
    h.go({}, list), go(h, 3);
    CHECK(h.place().top == 80 && h.strength() > 0.05f && h.strength() < 1);
    h.go(row(200, 40), list), go(h, 1);
    CHECK(h.place().top > 80 && h.place().top < 200);
    h.go({}, list), go(h, 100);
    CHECK(h.strength() == 0 && h.step({0.02f}) == never);
    h.go(row(40, 40), list);
    CHECK(h.place().top == 40);
    h.go(row(80, 40), list), h.step(at_once);
    CHECK(h.place().top == 80 && h.strength() == 1);
}

TEST(light_in_list, "FB-UI-07: in a list of songs the highlight follows the mouse, goes out when a key chooses a row, and comes back when the mouse is used again") {
    queue_bench b;
    const auto parts = b.f.parts();
    const auto queue = std::ranges::find(parts, std::wstring(L"Queue"), &part::name);
    CHECK(queue != parts.end());
    const float x = (*queue)->told(0).at.left + 7; // on the plate, before the numbers
    seen red(b.p, 1400, 900, [&] { b.f.draw(); });
    const auto at_row = [&](int n, float down = 0) { return red(x, queue_bench::row(n).y + down); };
    const int plain = at_row(7);
    b.f.pointer(queue_bench::row(5)), b.f.step(at_once);
    const int lit = at_row(5);
    CHECK(lit != plain && at_row(6) == plain);
    b.f.pointer(queue_bench::row(6)), go(b.f, 3);
    CHECK(at_row(5, -9) == plain && at_row(5, 14) == lit && at_row(6, 13) == plain);
    b.f.step(at_once);
    CHECK(at_row(5) == plain && at_row(6) == lit);

    b.click(queue_bench::row(6));
    const int both = at_row(6);
    CHECK(both != lit);
    CHECK(b.f.key({VK_DOWN})), b.f.step(at_once);
    const int selected = at_row(7);
    CHECK(at_row(6) == plain && selected != plain && selected != both);
    b.f.pointer(queue_bench::row(6)), b.f.step(at_once); // it rests
    CHECK(at_row(6) == plain);
    auto moved = queue_bench::row(6);
    b.f.pointer(point{moved.x + 1, moved.y}), b.f.step(at_once);
    CHECK(at_row(6) == lit);
    CHECK(b.f.key({VK_UP})), b.f.step(at_once);
    CHECK(at_row(6) == selected);
    b.f.wheel(0), b.f.step(at_once);
    CHECK(at_row(6) == both);

    b.f.press(moved, false), b.f.pointer(point{moved.x, moved.y + 70}); // it is carried away
    CHECK(b.f.carries());
    b.f.step(at_once);
    CHECK(at_row(6) == selected);
}

TEST(light_in_menu, "FB-UI-07: in a menu the highlight glides from entry to entry, also by the keys, and the entry whose menu is open keeps its plate") {
    painter p;
    const auto entry = [](const wchar_t* words) { return menu_item{.words = words, .run = [] {}}; };
    const menu m{entry(L"One"), entry(L"Two"), entry(L"Three")};
    menu_view v(p, m, false, L"", [](int) {});
    v.place({0, 0, v.size().width, v.size().height});
    const paints c = neutral_paints(false);
    seen red(p, 300, 200, [&] { p.stand_on(c.ground), p.ground({0, 0, 300, 200}), v.draw(p, c); });
    const auto at_entry = [&](int n, float down = 0) { return red(v.place_of(n).left + 5, centre(v.place_of(n)).y + down); };
    v.step(at_once);
    const int plain = at_entry(0);
    v.focus(0), v.step(at_once);
    const int lit = at_entry(0);
    CHECK(lit != plain && at_entry(1) == plain);
    v.focus(1), go(v, 3);
    const float half = height(v.place_of(0)) / 2;
    CHECK(at_entry(0, -half + 5) == plain && at_entry(0, half - 3) == lit && at_entry(1, half - 4) == plain);
    v.step(at_once);
    CHECK(at_entry(0) == plain && at_entry(1) == lit);
    v.open(1), v.focus(2), v.step(at_once);
    CHECK(at_entry(1) == lit && at_entry(2) == lit);
    v.focus(-1), v.step(at_once);
    CHECK(at_entry(1) == lit && at_entry(2) == plain);
}

TEST(light_elsewhere, "FB-UI-07: the rows of a flyout and of a search have the same highlight, and what a flyout shows next has none left") {
    bench b;
    const paints c = neutral_paints(false);
    flyout_rows rows([](std::function<void()>) {});
    const auto fill = [&] {
        rows.show({{.id = "a", .run = [] {}}, {.id = "b", .run = [] {}}, {.id = "c"}});
        rows.lay(0, 0, 300, 40, 0, 0);
    };
    fill();
    result_tiles tiles(b.f.tools(), L"Artists", {});
    tiles.show({{.name = L"One"}, {.name = L"Two"}, {.name = L"Three"}}, false);
    tiles.lay(0, 200, 620);
    seen red(b.p, 640, 400, [&] { b.p.stand_on(c.ground), b.p.ground({0, 0, 640, 400}), rows.draw(b.p, c), tiles.draw(b.p, c); });
    const int plain = red(5, 20);
    rows.hover(point{50, 20}), rows.step(at_once);
    const int lit = red(5, 20);
    CHECK(lit != plain);
    rows.hover(point{50, 60}), go(rows, 3);
    CHECK(red(5, 5) == plain && red(5, 36) == lit && red(5, 75) == plain);
    rows.hover(point{50, 100}), rows.step(at_once); // it cannot be chosen
    CHECK(red(5, 60) == plain && red(5, 100) == plain);
    rows.hover(point{50, 20}), rows.step(at_once);
    rows.show({}), fill();
    CHECK(red(5, 20) == plain);

    CHECK(result_tiles::columns(620) == 2);
    tiles.hover(point{50, 230}), tiles.step(at_once);
    CHECK(red(5, 230) == lit && red(325, 230) == plain);
    tiles.hover(point{400, 230}), go(tiles, 3);
    CHECK(red(5, 230) == plain && red(300, 230) == lit); // on its way over the gap
    tiles.step(at_once);
    CHECK(red(300, 230) == plain && red(325, 230) == lit);
}
