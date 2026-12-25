#include "bench.h"
#include "sheet.h"
#include "ui/now_playing.h"
#include "ui/transport.h"

using namespace segno;

TEST(paused_cover, "FB-UI-07: while the music is paused Now Playing's cover is a little smaller, and at its full size again when it goes on") {
    bench b({}, true, 1400, 890);
    b.f.show_now_playing(true);
    b.settle();
    auto& page = static_cast<now_playing&>(*b.f.parts()[0]);
    const auto go = [&](int steps) { for (int i = 0; i < steps; ++i) b.segno.pass(0.02), b.box->deliver(), b.f.step({0.02f, false}); };
    sheet s(1400, 890);
    b.p.use(s.dc.Get());
    const auto draw = [&] { s.draw([&] { b.f.draw(); }); };
    draw(), go(20), draw();
    const rect cover = page.shaded();
    CHECK(width(cover) > 500);
    const int x = static_cast<int>(cover.left) + 6, y = static_cast<int>(centre(cover).y), full = s.red(x, y);
    b.segno.press(service::button::pause);
    go(4), draw();
    CHECK(width(page.shaded()) == 0 && !page.way().moves());
    go(100), draw();
    CHECK(std::abs(s.red(x, y) - full) > 20); // the ground and the shadow are there now
    b.segno.press(service::button::play);
    b.settle(), draw(); // with Windows' animations off
    CHECK(width(page.shaded()) == width(cover) && s.red(x, y) == full);
}

TEST(paused_opened, "FB-UI-07: opened while the music is paused, Now Playing's cover appears with the page and is there in full") {
    const auto opened = [](bool moving) {
        bench b({}, true, 1400, 890);
        b.segno.press(service::button::pause), b.settle();
        sheet s(1400, 890);
        b.p.use(s.dc.Get());
        const auto draw = [&] { s.draw([&] { b.f.draw(); }); };
        draw();
        b.f.show_now_playing(true);
        if (moving)
            for (int i = 0; i < 100; ++i) b.segno.pass(0.02), b.box->deliver(), b.f.step({0.02f, false}), draw();
        for (int i = 0; i < 2; ++i) b.settle(), draw(); // the first drawing asks for the cover
        const point m = centre(b.f.parts()[0]->told(1).at);
        std::vector<int> all;
        for (int y = -200; y <= 260; y += 20) all.push_back(s.red(static_cast<int>(m.x), static_cast<int>(m.y) + y)), all.push_back(s.green(static_cast<int>(m.x), static_cast<int>(m.y) + y));
        b.p.use(nullptr);
        return all; // the cover and the shadow under it
    };
    CHECK(opened(true) == opened(false));
}

TEST(play_turns, "FB-UI-07: Play turns into Pause and back, and then asks for no more steps") {
    bench b;
    transport t(b.f.tools(), {.play = 58, .play_sign = 24, .sign = 20, .sign_quiet = 17, .button = 36});
    CHECK(t.step({0.02f}) == never);
    b.segno.press(service::button::pause);
    t.follow();
    CHECK(t.step({0.02f}) == 0);
    for (int i = 0; i < 100; ++i) t.step({0.02f});
    CHECK(t.step({0.02f}) == never);
    sheet s(60, 60);
    b.p.use(s.dc.Get());
    const auto sign = [&](float pause) { s.draw([&] { b.p.play_sign({30, 30}, 40, pause, standard_playing.ink); }); };
    sign(0);
    CHECK(s.red(30, 30) > 200 && s.red(17, 14) > 200 && s.red(46, 14) == 0); // a triangle that points to the right
    sign(1);
    CHECK(s.red(30, 30) == 0 && s.red(20, 14) > 200 && s.red(40, 14) > 200 && s.red(40, 46) > 200); // two bars
    sign(0.5f);
    CHECK(s.red(38, 30) > 200);
}
