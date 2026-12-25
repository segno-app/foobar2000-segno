#include "bench.h"
#include "sheet.h"
#include "ui/row_glide.h"

using namespace segno;

namespace {
constexpr size_t fresh = row_glide::none;
void go(row_glide& g, float seconds) {
    for (float left = seconds; left > 0; left -= 0.01f) g.step({0.01f});
}
} // namespace

TEST(rows_glide, "FB-UI-07: a row that stays glides to its new place, a new one fades in, and one that is gone fades out where it stood") {
    row_glide g;
    CHECK(!g.moves() && g.aside(7) == 0 && g.strength(7) == 1);
    g.change({2, 0, fresh}, {0, 40, 80, 120}, {0, 40, 80, 120}); // the second is gone, the third stands first
    CHECK(g.moves() && g.aside(0) == 80 && g.aside(1) == -40 && g.aside(2) == 0);
    CHECK(g.strength(0) == 1 && g.strength(2) == 0 && g.left().size() == 1 && g.left()[0].row == 1 && g.left()[0].top == 40);
    go(g, 0.1f);
    CHECK(g.aside(0) > 0 && g.aside(0) < 80 && g.strength(2) > 0 && g.strength(2) < 1 && g.left()[0].seen.x < 0.5f);
    const float on_its_way = g.aside(0);
    g.change({1, 0, 2}, {0, 40, 80, 120}, {0, 40, 80, 120}); // again, before it is there
    CHECK(near_to(g.aside(1), on_its_way - 40, 0.01f) && g.left().empty());
    go(g, 2);
    CHECK(!g.moves() && g.aside(0) == 0 && g.strength(2) == 1);
    g.change({0, fresh}, {0, 40, 80}, {0, 40});
    g.step(at_once);
    CHECK(!g.moves());
}

TEST(queue_glides, "FB-UI-07: when a song is removed from the queue the ones after it are drawn on their way, and a click finds them at their new place at once") {
    queue_bench b;
    sheet s(1400, 900);
    b.p.use(s.dc.Get());
    const auto draw = [&] { s.draw([&] { b.f.draw(); }); };
    // The column of the titles.
    const auto picture = [&] {
        draw();
        std::vector<int> all;
        for (int y = 200; y < 700; ++y)
            for (int x = 1080; x < 1180; ++x) all.push_back(s.red(x, y));
        return all;
    };
    draw(), b.settle();
    const auto before = picture();
    b.segno.remove({4});
    for (int i = 0; i < 3; ++i) b.segno.pass(0.02), b.box->deliver(), b.f.step({0.02f, false});
    const auto on_the_way = picture();
    for (int i = 0; i < 100; ++i) b.f.step({0.02f, false});
    const auto after = picture();
    CHECK(before != on_the_way && on_the_way != after && before != after);
    for (int i = 0; i < 5; ++i) b.f.step({0.02f, false});
    CHECK(picture() == after);
    b.segno.remove({4});
    b.box->deliver(), b.f.step({0.02f, false});
    b.f.press(queue_bench::row(4), false), b.f.release(queue_bench::row(4));
    const auto parts = b.f.parts();
    CHECK((*std::ranges::find(parts, std::wstring(L"Queue"), &part::name))->told(0).row == 5); // under the heading
}
