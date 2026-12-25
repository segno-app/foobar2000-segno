#include "bench.h"
#include "draw/cover.h"
#include "draw/cover_cache.h"
#include "draw/ground.h"
#include "draw/scroller.h"
#include "list_page.h"
#include "look/cover_colours.h"
#include "look/measures.h"
#include "sheet.h"
#include "window/surface.h"

using namespace segno;

static ComPtr<ID2D1Bitmap1> grey_cover(painter& p) {
    const std::vector<uint32_t> pixels(size_t{64} * 64, 0xFF808080);
    return upload_cover(p, pixels);
}

TEST(cover_shape, "Design guide §4: a cover has round corners by its size, and a fine light edge") {
    CHECK(measure::cover_corner(40) == 4 && measure::cover_corner(100) == 6 && measure::cover_corner(208) == 8);
    painter p;
    sheet s(220, 220);
    p.use(s.dc.Get());
    const auto bits = grey_cover(p);
    s.draw([&] { draw_cover(p, neutral_paints(false), {10, 10, 210, 210}, bits.Get(), false); });
    CHECK(s.red(10, 10) == 0 && s.red(209, 209) == 0); // outside the corner
    CHECK(s.red(100, 100) == 0x80);
    CHECK(s.red(100, 10) > 0x85 && s.red(100, 12) == 0x80); // the edge is one pixel
}

TEST(cover_missing, "Design guide §4: a missing cover is a quiet tile with a sign") {
    painter p;
    sheet s(100, 100);
    p.use(s.dc.Get());
    s.draw([&] { draw_cover(p, neutral_paints(false), {0, 0, 100, 100}, nullptr, false); });
    const int tile = s.red(15, 50);
    int signs = 0;
    for (int y = 30; y < 70; ++y)
        for (int x = 30; x < 70; ++x) signs += s.red(x, y) > tile + 20;
    CHECK(tile > 5 && tile < 40);
    CHECK(signs > 20);
}

TEST(cover_bad_picture, "Pixels that make no square give no picture") {
    painter p;
    sheet s(4, 4);
    p.use(s.dc.Get());
    CHECK(!upload_cover(p, std::vector<uint32_t>(10)) && !upload_cover(p, {}));
}

TEST(covers_limit, "The covers stay under their limit in bytes: the one not used for longest goes first") {
    painter p;
    sheet s(4, 4);
    p.use(s.dc.Get());
    const std::vector<uint32_t> pixels(size_t{16} * 16, 0xFF808080); // 1024 bytes
    cover_cache covers(3000);
    covers.add(p, "a", pixels);
    covers.add(p, "a", pixels); // counts once
    covers.add(p, "b", pixels);
    CHECK(covers.find(p, "a") && covers.find(p, "b") && covers.find(p, "a"));
    covers.add(p, "c", pixels);
    CHECK(covers.find(p, "a") && !covers.find(p, "b") && covers.find(p, "c"));
    covers.add(p, "large", std::vector<uint32_t>(size_t{32} * 32));
    CHECK(covers.find(p, "large") && !covers.find(p, "a") && !covers.find(p, "c"));
}

TEST(covers_device, "Covers of a graphics device that is gone are asked for again") {
    painter p;
    const std::vector<uint32_t> pixels(16);
    cover_cache covers;
    covers.add(p, "a", pixels); // there is no device yet
    CHECK(!covers.find(p, "a"));
    for (int device = 0; device < 2; ++device) {
        sheet s(4, 4);
        p.use(s.dc.Get());
        CHECK(!covers.find(p, "a"));
        covers.add(p, "a", pixels);
        CHECK(covers.find(p, "a"));
        p.use(nullptr);
    }
}

TEST(page_colours, "FB-UI-02, FB-UI-03: an album's page has its cover's colours, also when they come late, and all others are neutral, dark or light as Windows is") {
    bench b;
    sheet s(1400, 900);
    b.p.use(s.dc.Get());
    const auto open = [&](cover_id of) {
        auto made = std::make_unique<list_page>();
        auto* const list = made.get();
        list->own = std::move(of);
        b.f.tools().open(std::move(made));
        return list;
    };
    const auto accent_of = [&](list_page* list) {
        s.draw([&] { b.f.draw(); });
        return list->painted;
    };
    const auto cover = [](const char* id) { return page_paints(cover_colours(invented_cover(id, cover_colours_side))).accent; };
    const colour dark = neutral_paints(false).accent;
    auto* const first = open({});
    b.settle();
    CHECK(accent_of(first) == dark); // though music plays
    first->own = {"green"}; // as when its answer comes
    b.settle();
    CHECK(accent_of(first) == cover("green"));
    auto* const second = open({"red"});
    b.f.step(at_once);
    CHECK(accent_of(second) == dark); // not known yet
    b.segno.pass(0.03);
    b.box->deliver();
    b.f.step({0.1f});
    CHECK(accent_of(second) != dark && accent_of(second) != cover("red")); // on its way
    b.f.step(at_once);
    CHECK(accent_of(second) == cover("red") && b.f.colours().accent == cover("red"));
    b.f.go(-1);
    b.settle();
    CHECK(accent_of(first) == cover("green"));

    b.light = true;
    b.f.windows_colours_changed();
    b.f.step(at_once);
    CHECK(accent_of(first) == cover("green"));
    first->own = {};
    b.settle();
    CHECK(accent_of(first) == neutral_paints(true).accent);

    b.segno.library = b.segno.pictures = stand_in::mood::fails;
    first->own = {"red"};
    b.settle();
    CHECK(accent_of(first) == neutral_paints(true).accent);
    b.segno.pictures = stand_in::mood::answers;
    b.f.step(at_once), b.settle();
    CHECK(accent_of(first) == neutral_paints(true).accent); // it does not ask again and again
    b.segno.tell(change::connection);
    b.settle();
    CHECK(accent_of(first) == cover("red"));
}

TEST(strips
, "FB-Q-02: a list fades into the ground at an end where it goes on, and only there") {
    painter p;
    sheet s(200, 200);
    p.use(s.dc.Get());
    const paints c = neutral_paints(false);
    scroller list;
    list.place({20, 0, 180, 200}, 1000);
    auto picture = [&] {
        p.stand_on(c.ground);
        p.ground({0, 0, 200, 200});
        list.begin(p);
        p.box({20, -1000, 180, 1000}, 0, c.ink);
        list.end(p, c);
    };
    s.draw(picture);
    CHECK(s.red(100, 1) > 200 && s.red(100, 199) < 40);
    list.go(400);
    list.step(at_once);
    s.draw(picture);
    CHECK(s.red(100, 1) < 40 && s.red(100, 199) < 40 && s.red(100, 100) > 200);
    list.go(list.most());
    list.step(at_once);
    s.draw(picture);
    CHECK(s.red(100, 1) < 40 && s.red(100, 199) > 200);
}

TEST(ground_flat, "FB-UI-03: Now Playing's ground is the cover's own colour everywhere, but for the shadow under the cover") {
    painter p;
    sheet s(800, 800);
    p.use(s.dc.Get());
    ground g;
    s.draw([&] {
        g.lay(p, now_playing_paints(standard_playing), 800, 800, {100, 100, 300, 300});
        p.ground({0, 0, 800, 800});
    });
    const auto is_ground = [&](int x, int y) { return s.red(x, y) == 22 && s.green(x, y) == 23; };
    for (int i = 0; i < 800; i += 7) CHECK(is_ground(i, 0) && is_ground(799, i) && is_ground(i, 799) && is_ground(i, 500));
    CHECK(s.green(200, 305) < 20);
}

TEST(field_colours_match, "FB-SES-03: Windows' text field has the ground of the frame that is drawn round it, on a page and in a dialog") {
    painter p;
    sheet s(40, 40);
    p.use(s.dc.Get());
    auto light = standard_playing;
    std::swap(light.ground, light.ink);
    for (const paints& page : {neutral_paints(false), neutral_paints(true), page_paints(light)})
        for (const paints& c : {page, on_over(page)}) {
            s.draw([&] { p.box({0, 0, 40, 40}, 0, c.ground), p.box({0, 0, 40, 40}, 0, c.field); });
            const auto field = field_of(c);
            CHECK(std::abs(s.red(20, 20) - GetRValue(field.ground)) <= 1 && std::abs(s.green(20, 20) - GetGValue(field.ground)) <= 1);
            CHECK(caption_of(c).dark == (GetGValue(field.ink) > GetGValue(field.ground)));
        }
}

TEST(over_shadow, "FB-UI-05: what lies over the page throws a soft shadow, further down than up, also over a picture of the ground") {
    painter p;
    sheet s(300, 300);
    p.use(s.dc.Get());
    const paints c = neutral_paints(true);
    s.draw([&] {
        p.box({0, 0, 300, 300}, 0, c.ground);
        const painter::moved down(p, 1, 0, 50);
        draw_over(p, on_over(c), {100, 50, 200, 150}, 8);
    });
    const int flat = s.red(5, 5), above = s.red(150, 95), below = s.red(150, 205);
    CHECK(below < above && above < flat && s.red(150, 260) == flat && s.red(150, 150) > flat);
}

TEST(shadow_ends, "FB-UI-03: the shadow on the flat ground has no straight steps: one colour gives way to the next pixel by pixel") {
    painter p;
    sheet s(800, 800);
    p.use(s.dc.Get());
    ground g;
    auto colours = standard_playing;
    std::swap(colours.ground, colours.ink); // light, where the steps show
    s.draw([&] {
        g.lay(p, now_playing_paints(colours), 800, 800, {250, 250, 550, 550});
        p.ground({0, 0, 800, 800});
    });
    const int flat = s.green(5, 5);
    int mixed = 0;
    for (int x = 195; x < 215; ++x) { // the shadow's end, along the cover's middle
        int own = 0;
        for (int y = 380; y < 430; ++y) own += s.green(x, y) == flat;
        mixed += own > 0 && own < 50;
    }
    CHECK(mixed > 5);
    for (int i = 0; i < 800; i += 7) CHECK(s.green(i, 60) == flat && s.green(60, i) == flat && s.green(740, i) == flat);
}

TEST(whole_frame, "Every state of the frame draws, on one device after another") {
    bench b({.queue_open = true}, true, 1200, 700);
    painter& p = b.p;
    frame& f = b.f;
    for (int device = 0; device < 2; ++device) {
        sheet s(1200, 700);
        p.use(s.dc.Get());
        f.resize(1200, 700);
        s.draw([&] { f.draw(); });
        const int page = s.green(400, 300);
        CHECK(page > 10);
        f.show_now_playing(true);
        f.step({0.05f});
        s.draw([&] { f.draw(); }); // on its way
        f.step(at_once);
        s.draw([&] { f.draw(); });
        CHECK(s.green(1100, 60) > page && s.green(1100, 680) > page); // it covers the queue and the player bar
        f.show_now_playing(false);
        f.step(at_once);
        p.use(nullptr);
    }
}

TEST(fade, "FB-UI-03: new colours come gradually, from what is shown at that moment") {
    const paints a = neutral_paints(false);
    paints b = a;
    b.accent = now_playing_paints(standard_playing).ground;
    colour_fade f(a);
    CHECK(!f.step({1}));
    f.go(b);
    CHECK(f.now() == a);
    CHECK(f.step({0.1f}) && f.now() != a && f.now() != b);
    const paints between = f.now();
    f.go(a);
    CHECK(f.now() == between);
    f.step({0.001f});
    CHECK(near_to(f.now().accent.d2d().r, between.accent.d2d().r));
    CHECK(!f.step({1}) && f.now() == a);
}

TEST(surface_again, "A window gets a new surface after the last one was dropped, and follows its size") {
    const HWND w = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 300, 200, nullptr, nullptr, nullptr, nullptr);
    {
        surface s(w);
        ComPtr<ID2D1DeviceContext> last; // as the painter holds it
        for (int i = 0; i < 3; ++i) {
            last = s.begin();
            CHECK(last && s.end());
            s.drop();
        }
        CHECK(s.begin() && s.end());
        const float before = s.size().width;
        SetWindowPos(w, nullptr, 0, 0, 600, 200, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        CHECK(s.begin() && s.end() && s.size().width == 2 * before);
        SetWindowPos(w, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        CHECK(!s.begin()); // nothing to draw into
    }
    DestroyWindow(w);
}
