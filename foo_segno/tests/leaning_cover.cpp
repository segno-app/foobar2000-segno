#include "bench.h"
#include "draw/lean.h"
#include "sheet.h"
#include "ui/album_view.h"
#include "ui/artist_view.h"
#include "ui/now_playing.h"
#include "ui/playlist_view.h"

using namespace segno;

TEST(lean_away, "FB-UI-07: a large cover leans 6.5 degrees at most, away from the mouse, and swings back when the mouse has gone") {
    lean l;
    const rect cover{100, 100, 300, 300};
    CHECK(l.flat() && l.step({0.02f}) == never);
    l.go(point{299.9f, 200}, cover);
    CHECK(l.step({0.02f}) == 0 && !l.flat());
    for (int i = 0; i < 200; ++i) l.step({0.02f});
    CHECK(near_to(l.now().across, 6.5f, 0.05f) && l.now().down == 0 && l.step({0.02f}) == never);
    l.go(point{200, 150}, cover), l.step(at_once);
    CHECK(l.now().across == 0 && l.now().down == -3.25f);
    l.go(point{301, 150}, cover); // beside it
    float most = 0;
    for (int i = 0; i < 200; ++i) l.step({0.02f}), most = std::max(most, l.now().down);
    CHECK(most > 0 && most < 1 && l.flat()); // past its place once
}

TEST(lean_drawn, "FB-UI-07: the side of a cover under the mouse goes back, at every scaling") {
    painter p;
    for (const int scale : {1, 2}) {
        const auto size = static_cast<UINT>(300 * scale);
        sheet s(size, size);
        s.dc->SetDpi(96.f * static_cast<float>(scale), 96.f * static_cast<float>(scale));
        p.use(s.dc.Get());
        const auto draw = [&](tilt by) { s.draw([&] { p.turned({150, 150}, by, 520, [&] { p.box({50, 50, 250, 250}, 0, standard_playing.ink); }); }); };
        const auto lit = [&](int x, int y) { return s.red(x * scale, y * scale) > 200; };
        draw({});
        CHECK(lit(53, 53) && lit(246, 53) && lit(53, 246) && lit(246, 246) && !lit(47, 150));
        draw({.across = 20});
        CHECK(!lit(235, 53) && !lit(235, 246) && lit(235, 150) && lit(60, 47) && lit(60, 252)); // the right side is smaller
        draw({.down = 20});
        CHECK(!lit(53, 235) && !lit(246, 235) && lit(150, 235) && lit(47, 60) && lit(252, 60)); // the lower one
    }
    p.use(nullptr);
}

TEST(lean_on_pages, "FB-UI-07: covers lean on an album's, an artist's and a playlist's page and in Now Playing, and stand flat while a menu is open and while the music is dragged") {
    bench b;
    sheet s(1400, 900);
    b.p.use(s.dc.Get());
    const auto picture = [&] {
        s.draw([&] { b.f.draw(); });
        std::vector<int> all;
        for (int y = 60; y < 500; y += 3)
            for (int x = 0; x < 700; x += 3) all.push_back(s.red(x, y));
        return all;
    };
    const auto open = [&](std::unique_ptr<page> one) {
        b.f.tools().open(std::move(one)), b.settle();
        b.f.pointer(point{700, 700}), b.f.step(at_once), picture(), b.settle();
        return picture();
    };
    // The middle of a leaning cover stays where it is, and its shadow is still below it.
    const auto leans = [&](std::unique_ptr<page> one, int side, bool shaded) {
        const auto flat = open(std::move(one));
        const int x = 24 + side / 2, y = 64 + side / 2, middle = s.red(x, y), ground = s.red(600, 700);
        b.f.pointer(point{40, 80}), b.f.step(at_once);
        CHECK(picture() != flat && std::abs(middle - ground) > 8 && std::abs(s.red(x, y) - middle) < 8);
        CHECK(!shaded || s.red(x, 64 + side + 8) < ground - 1);
    };
    const auto& by = b.segno.all.front().by.front();
    leans(std::make_unique<artist_view>(b.f.tools(), by.artist_id, b.segno.all.front().artist_name), 400, true);
    leans(std::make_unique<playlist_view>(b.f.tools(), b.segno.lists[0]), 400, false);
    leans(std::make_unique<album_view>(b.f.tools(), b.segno.all[4]), 400, true);
    const auto flat = open(std::make_unique<album_view>(b.f.tools(), b.segno.all[3]));
    const point on_cover{120, 120};
    b.f.pointer(on_cover), b.f.step(at_once);
    CHECK(picture() != flat);
    b.f.menu_open(true), b.f.step(at_once);
    CHECK(picture() == flat);
    b.f.menu_open(false), b.f.step(at_once);
    CHECK(picture() != flat);
    b.f.press(on_cover, false), b.f.pointer(point{1000, 700}); // what is carried is drawn there
    CHECK(b.f.carries());
    b.f.step(at_once);
    CHECK(picture() == flat);
    b.f.cancel_press();

    b.f.resize(1190, 620); // so low that the list scrolls, and so narrow that the shadow reaches it
    b.f.show_now_playing(true), b.settle();
    auto& playing = static_cast<now_playing&>(*b.f.parts()[0]);
    b.f.pointer(centre(playing.list().area())), b.f.wheel(99), b.f.step(at_once); // to its beginning, so that it goes on below
    b.f.pointer(point{1180, 100}), b.f.step(at_once);
    const rect cover = playing.shaded();
    CHECK(width(cover) > 300);
    b.f.pointer(point{cover.left + 20, cover.top + 20}), b.f.step(at_once);
    CHECK(width(playing.shaded()) == 0); // its shadow leans along, so it is not in the ground
    picture();
    const rect list = playing.list().area();
    const int edge = static_cast<int>(list.left), below = static_cast<int>(list.bottom) - 3; // where the list goes on below
    CHECK(s.red(edge - 3, below) < s.red(edge + 60, below) - 8); // the shadow reaches it, as dark as beside it: the strip there begins further left,
    const int ground = s.red(edge + 60, below);
    CHECK(ground - s.red(edge + 3, below) > (ground - s.red(edge - 3, below)) / 2); // and goes on over it, getting weaker
    b.f.pointer(point{1180, 100}), b.f.step(at_once);
    CHECK(width(playing.shaded()) == width(cover));
}
