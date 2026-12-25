#include "bench.h"
#include "draw/circles.h"
#include "sheet.h"

using namespace segno;

namespace {

float at_same_pace(float t) { return t; }
constexpr circles<int>::pace plain{1, at_same_pace};
constexpr rect panel{0, 0, 1400, 900};

// A frame whose movements take their time, drawn, so that it knows where its covers stand. The albums' page is open.
struct way_bench : bench {
    sheet s{1400, 900};
    way_bench() {
        p.use(s.dc.Get());
        f.open(section::albums);
        settle();
        draw();
        settle();
        go(0.02f);
    }
    ~way_bench() { p.use(nullptr); }
    void draw() {
        s.draw([&] { f.draw(); });
    }
    void go(float seconds, float frame = 0.02f) {
        for (float left = seconds; left > 0.001f; left -= frame) {
            segno.pass(frame);
            box->deliver();
            f.step({frame, false});
            draw();
        }
    }
    const page_way& way() const { return f.way(); }
    const std::vector<page_way::circle>& all() const { return way().looks().all(); }
    // The first album's cover in the grid.
    rect cover() {
        const auto spot = f.told_at({330, 260});
        const rect all_of_it = spot.of->told(spot.stop, 0).at;
        return {all_of_it.left, all_of_it.top, all_of_it.right, all_of_it.top + width(all_of_it)};
    }
    void press(point there) { f.press(there, false), f.release(there); }
};

bool same(point a, point b) { return near_to(a.x, b.x) && near_to(a.y, b.y); }

} // namespace

TEST(circles_turn, "FB-UI-07: a circle that turns round goes on from where it is, back and forth, and ends where it began") {
    circles<int> c(1);
    c.begin(2, {0, 0}, plain);
    c.step({0.5f});
    CHECK(near_to(c.all()[0].part(), 0.5f) && c.newest() == 2);
    c.turn(c.all()[0], plain);
    CHECK(near_to(c.all()[0].part(), 0.5f) && c.newest() == 1);
    c.step({0.5f});
    CHECK(near_to(c.all()[0].part(), 0.125f)); // what is left of the time, squared
    c.turn_back(c.all()[0], plain);
    CHECK(std::abs(c.all()[0].part() - 0.125f) < 0.01f && c.newest() == 2);
    c.turn(c.all()[0], plain);
    CHECK(!c.step({1}) && c.under() == 1);
}

TEST(circles_uncover, "FB-UI-07: what lay whole on the panel shrinks away from what is under it") {
    circles<int> c(1);
    c.uncover(2, {0, 0}, plain);
    CHECK(c.newest() == 2 && c.seen() == 1 && c.all()[0].part() == 1);
    c.step({0.6f});
    CHECK(c.seen() == 2 && c.moves());
    CHECK(!c.step({0.6f}) && c.under() == 2);
}

TEST(page_opens, "FB-UI-07: a page grows from the cover that was clicked, takes the mouse at once, and Back turns it round from where it is") {
    way_bench b;
    const rect from = b.cover();
    b.press(centre(from));
    CHECK(b.f.can_go(-1) && b.all().size() == 1 && same(b.all()[0].from, centre(from)));
    CHECK(b.way().front().page == b.all()[0].to.page && b.way().looks().under().picture);
    b.go(0.1f);
    const float part = b.all()[0].part();
    CHECK(part > 0.3f && part < 0.9f);
    b.f.go(-1);
    CHECK(b.all().size() == 1 && !b.all()[0].grows() && near_to(b.all()[0].part(), part) && !b.way().looks().under().picture);
    b.f.go(1); // and once more
    CHECK(b.all().size() == 1 && b.all()[0].grows() && std::abs(b.all()[0].part() - part) < 0.01f);
    b.go(1);
    CHECK(!b.way().moves() && !b.way().front().picture);
}

TEST(page_back, "FB-UI-07: on the way back the page shrinks to the cover that it came from, wherever that is now") {
    way_bench b;
    const rect from = b.cover();
    b.press(centre(from));
    b.go(1);
    b.f.go(-1);
    CHECK(b.all().size() == 1 && !b.all()[0].grows() && same(b.all()[0].from, centre(from)));
    b.go(1);
    CHECK(!b.way().moves());
    b.f.go(1);
    b.go(1);
    b.f.go(-1);
    b.go(1);
    b.press(centre(from));
    b.go(1);
    b.f.resize(1200, 900); // other columns
    b.settle();
    b.go(0.02f);
    b.f.go(-1);
    CHECK(b.f.flight().flies() && !same(b.all()[0].from, centre(from)));
}

TEST(page_cover_flies, "FB-UI-07: the clicked cover flies to its large place and home again, and meanwhile no page shows it") {
    way_bench b;
    const rect from = b.cover();
    b.press(centre(from));
    CHECK(b.f.flight().flies() && near_to(b.f.flight().place().left, from.left) && near_to(width(b.f.flight().place()), width(from)));
    b.go(0.1f);
    CHECK(width(b.f.flight().place()) > width(from) + 10);
    b.go(1);
    CHECK(!b.f.flight().flies());
    b.f.go(-1);
    CHECK(b.f.flight().flies() && width(b.f.flight().place()) > width(from) + 10);
    b.go(0.08f);
    CHECK(b.f.flight().flies() && b.f.flight().place().right < 340 && std::abs(b.s.red(410, 450) - b.s.red(600, 700)) < 3); // the page that leaves has only its ground there
    b.go(1);
    CHECK(!b.f.flight().flies());
    b.f.wheel(-20); // the cover is out of sight when the page is left
    b.f.open(section::artists);
    b.go(1);
    b.f.go(-1);
    CHECK(!b.f.flight().flies());
}

TEST(page_from_words, "FB-UI-07: without a cover a page grows from the word or the menu that opened it") {
    way_bench b;
    const point home = centre(b.f.told_at({200, 24}).of->told(1).at); // after Back
    b.press(home);
    CHECK(b.all().size() == 1 && std::abs(b.all()[0].from.x - home.x) < 60 && b.all()[0].from.y < 48);
    b.go(1);
    b.f.go(-1);
    b.go(1);
    const rect one = b.cover();
    std::optional<point> there = point{one.left + 20, one.top + 30};
    for (const auto& e : b.f.menu_at(there))
        if (e.words == L"Show artist") {
            e.run();
            break;
        }
    CHECK(b.all().size() == 1 && same(b.all()[0].from, *there));
}

TEST(pages_three, "FB-UI-07: at most three pages are on their way, and a fourth finishes the oldest") {
    way_bench b;
    for (const section s : {section::home, section::artists, section::albums, section::home, section::artists}) {
        b.f.open(s);
        b.go(0.04f);
        CHECK(b.all().size() <= 3);
    }
    CHECK(b.all().size() == 3 && b.all()[0].t > b.all()[2].t);
    b.go(1);
    CHECK(!b.way().moves() && !b.way().front().picture);
}

TEST(page_at_once, "FB-UI-07: with Windows' animations off, and when the panel gets another size, the next page is there at once") {
    way_bench b;
    b.press(centre(b.cover()));
    b.f.step(at_once);
    CHECK(!b.way().moves() && !b.f.flight().flies());
    b.f.go(-1);
    CHECK(b.way().moves() && !b.all()[0].to.picture); // nothing is painted for a way that nobody sees
    b.f.step({0.02f});
    b.draw();
    CHECK(!b.way().moves()); // without its picture it cannot go on
    b.press(centre(b.cover()));
    b.f.resize(1300, 900);
    CHECK(!b.way().moves() && !b.f.flight().flies());
}

TEST(page_colours_late, "FB-UI-03, FB-UI-07: a page opens neutral until its cover's colours are there, which then spread from the large cover") {
    way_bench b;
    b.segno.delay = 0.3;
    const auto neutral = b.f.caption();
    b.press(centre(b.cover()));
    b.go(0.1f);
    CHECK(b.f.caption() == neutral && b.all().size() == 1);
    b.go(0.24f);
    CHECK(b.all().back().to.again && b.all().back().from.x > 100 && b.all().back().from.x < 500);
    b.f.go(-1); // both looks of the page go as one
    CHECK(std::ranges::count_if(b.all(), [](const auto& c) { return !c.grows(); }) == 1 && b.way().front().colours.ground != b.all().back().to.colours.ground);
    b.segno.delay = 0.02;
    b.go(1);
    CHECK(b.f.caption() == neutral);
    b.press(centre(b.cover()));
    b.go(1);
    CHECK(b.f.caption() != neutral);
}

TEST(playing_unfolds, "FB-UI-07: Now Playing grows from the cover in the player bar and shrinks back into it, and its cover flies along") {
    way_bench b;
    const point bar = centre(b.f.told_at({30, 870}).of->told(0).at);
    b.f.show_now_playing(true);
    CHECK(b.all().size() == 1 && b.all()[0].from.x < 80 && b.all()[0].from.y > 836 && b.f.flight().flies());
    CHECK(bar.y > 836);
    b.go(1);
    CHECK(!b.way().moves() && !b.f.flight().flies());
    b.f.show_now_playing(false);
    CHECK(!b.all()[0].grows() && b.all()[0].to.picture && b.f.flight().flies());
    b.segno.jump(12); // it changes at once inside the circle
    const auto* const was = b.all()[0].to.picture.Get();
    b.go(0.06f);
    CHECK(b.all().size() == 1 && b.all()[0].to.picture.Get() != was);
    b.go(1);
    CHECK(!b.way().moves());
}

TEST(playing_from_the_bar, "FB-UI-07: Now Playing grows from the cover's place in the player bar, also when another cover stands there and none can fly") {
    way_bench b;
    b.segno.jump(12); // the bar has the new cover at once, Now Playing waits for its colours
    b.draw();
    b.f.show_now_playing(true);
    CHECK(b.all().size() == 1 && !b.f.flight().flies() && b.all()[0].from.x < 80 && b.all()[0].from.y > 836);
}

TEST(pieces_come, "FB-UI-07: a piece comes when the circle's edge has reached all of it, from a little nearer to the middle, and costs nothing before") {
    painter p;
    sheet s(200, 100);
    p.use(s.dc.Get());
    const colour white = neutral_paints(true).over;
    const auto lit = [&](float radius) {
        s.draw([&] {
            const painter::reached come(p, {0, 50}, radius, 200);
            p.box({100, 40, 120, 60}, 0, white);
        });
        return std::pair(s.red(97, 50), s.red(110, 50));
    };
    CHECK(lit(105).second == 0);
    const auto [before, on] = lit(118);
    CHECK(on > 60 && on < 230 && before > 0);
    CHECK(lit(140).second > 230 && lit(140).first == 0);
}

TEST(playing_covers_nothing, "FB-UI-07: beside the circle nothing of Now Playing lies over the page, neither while it opens nor while it closes") {
    bench b;
    sheet s(1400, 900);
    b.p.use(s.dc.Get());
    b.segno.jump(0); // more songs than there is room for: the list fades out below
    const auto draw = [&] { s.draw([&] { b.f.draw(); }); };
    for (int i = 0; i < 4; ++i) b.settle(), draw();
    constexpr int each = 6;
    const auto beside = [&] { // where the circle, which begins at the bottom left, is not at first and at last
        std::vector<int> all;
        for (int y = 60; y < 700; y += each)
            for (int x = 700; x < 1380; x += each) all.push_back(s.red(x, y));
        return all;
    };
    const auto page = beside();
    const auto go = [&](float seconds) { b.segno.pass(seconds), b.box->deliver(), b.f.step({seconds, false}), draw(); };
    go(0.02f);
    b.f.show_now_playing(true);
    go(0.02f);
    CHECK(beside() == page);
    for (int i = 0; i < 60; ++i) go(0.02f);
    CHECK(beside() != page);
    b.f.show_now_playing(false);
    go(0.02f);
    for (int i = 0; i < 7; ++i) go(0.02f);
    CHECK(beside() == page);
    b.p.use(nullptr);
}

TEST(playing_waveform, "FB-UI-07: each time that Now Playing opens its waveform rises from nothing, from left to right, and with animations off it is there") {
    way_bench b;
    const auto high = [&](float part) { // of the highest of the bars there
        const int x = static_cast<int>(part * 1400);
        int y = 899;
        const auto bars = [&] {
            for (int i = 1; i < 28; ++i)
                if (b.s.red(x + i, y) != b.s.red(x, y)) return true;
            return false;
        };
        while (y > 500 && bars()) --y;
        return 899 - y;
    };
    for (int time = 0; time < 2; ++time) {
        b.f.show_now_playing(true);
        b.go(0.4f);
        const int left = high(0.1f), right = high(0.9f);
        b.go(1);
        CHECK(high(0.1f) > 40 && std::abs(left - high(0.1f)) < 12 && high(0.9f) > 40 && right < high(0.9f) / 2);
        b.f.show_now_playing(false);
        b.go(1);
    }
    b.f.show_now_playing(true);
    b.f.step(at_once);
    b.draw();
    const int there = high(0.9f);
    b.go(1);
    CHECK(there > 40 && there == high(0.9f));
    b.f.show_now_playing(false);
    b.go(0.04f);
    b.f.show_now_playing(true); // it only turns round
    b.go(0.3f);
    CHECK(high(0.9f) == there);
}

TEST(page_cover_leans, "FB-UI-07: a cover that leans when it is left comes upright on its way, and flies out flat under the mouse") {
    way_bench b;
    b.press(centre(b.cover()));
    b.f.pointer(point{60, 100}); // over the large cover's place
    b.go(0.2f);
    const auto* const shown = dynamic_cast<const page*>(b.f.parts()[3]);
    CHECK(b.f.flight().flies() && shown && shown->large() && shown->large()->by.across == 0 && shown->large()->by.down == 0);
    b.go(1);
    const auto picture = [&] {
        std::vector<int> all;
        for (int y = 60; y < 480; y += 3)
            for (int x = 20; x < 440; x += 3) all.push_back(b.s.red(x, y));
        return all;
    };
    const auto apart = [](const std::vector<int>& one, const std::vector<int>& other) {
        int sum = 0;
        for (size_t i = 0; i < one.size(); ++i) sum += std::abs(one[i] - other[i]);
        return sum;
    };
    b.f.pointer(point{700, 600});
    b.go(1);
    const auto flat = picture();
    b.f.pointer(point{60, 100});
    b.go(1);
    const auto leaning = picture();
    CHECK(apart(leaning, flat) > 1000);
    b.f.go(-1);
    b.draw();
    CHECK(b.f.flight().flies() && apart(picture(), leaning) < apart(leaning, flat) / 2);
}

TEST(kept_pictures, "FB-UI-07: a picture that is kept is whole, also when it is made while its page appears") {
    painter p;
    sheet s(100, 100);
    p.use(s.dc.Get());
    const colour white = neutral_paints(true).over;
    const auto draw = [&](bool appears) {
        s.draw([&] {
            ComPtr<ID2D1Bitmap1> kept;
            const auto make = [&] { kept = p.painted(50, 50, 96, [&] { p.box({0, 0, 50, 50}, 0, white); }); };
            if (appears) {
                const painter::moved faint(p, 0.3f, 20, 0);
                const painter::reached not_yet(p, {0, 0}, 0, 100);
                make();
            } else make();
            p.picture(kept.Get(), {0, 0, 50, 50}, 0);
        });
        return std::pair(s.red(3, 25), s.red(46, 25));
    };
    CHECK(draw(false).first > 200 && draw(true) == draw(false));
}
