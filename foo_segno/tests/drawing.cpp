#include "draw/cover.h"
#include "draw/cover_cache.h"
#include "draw/ground.h"
#include "draw/scroller.h"
#include "list_page.h"
#include "look/measures.h"
#include "test.h"
#include "ui/frame.h"
#include "window/surface.h"

#include <d3d11.h>

using namespace segno;

constexpr passed at_once{0, true};

// A picture in memory, drawn by Windows' software device, so that it is the same on every machine.
struct sheet {
    ComPtr<ID2D1DeviceContext> dc;
    ComPtr<ID2D1Bitmap1> target, copy;
    D2D1_MAPPED_RECT seen{};

    sheet(UINT w, UINT h) {
        ComPtr<ID3D11Device> d3d;
        ComPtr<IDXGIDevice> dxgi;
        ComPtr<ID2D1Factory1> factory;
        ComPtr<ID2D1Device> device;
        D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, &d3d, nullptr, nullptr);
        d3d.As(&dxgi);
        D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, IID_PPV_ARGS(&factory));
        factory->CreateDevice(dxgi.Get(), &device);
        device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc);
        const auto format = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
        dc->CreateBitmap({w, h}, nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, format), &target);
        dc->CreateBitmap({w, h}, nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, format), &copy);
        dc->SetTarget(target.Get());
    }
    template <class F>
    void draw(F f) {
        if (seen.bits) copy->Unmap();
        dc->BeginDraw();
        dc->Clear();
        f();
        CHECK(SUCCEEDED(dc->EndDraw()));
        copy->CopyFromBitmap(nullptr, target.Get(), nullptr);
        copy->Map(D2D1_MAP_OPTIONS_READ, &seen);
    }
    int red(int x, int y) const { return seen.bits[y * seen.pitch + x * 4 + 2]; }
    int green(int x, int y) const { return seen.bits[y * seen.pitch + x * 4 + 1]; }
};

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
    s.draw([&] { draw_cover(p, page_paints(standard_album), {10, 10, 210, 210}, bits.Get()); });
    CHECK(s.red(10, 10) == 0 && s.red(209, 209) == 0); // outside the corner
    CHECK(s.red(100, 100) == 0x80);
    CHECK(s.red(100, 10) > 0x85 && s.red(100, 12) == 0x80); // the edge is one pixel
}

TEST(cover_missing, "Design guide §4: a missing cover is a quiet tile with a sign") {
    painter p;
    sheet s(100, 100);
    p.use(s.dc.Get());
    s.draw([&] { draw_cover(p, page_paints(standard_album), {0, 0, 100, 100}, nullptr); });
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

TEST(page_colours, "FB-UI-02: a page brings its own colours, also when they come late, and Back brings back those before") {
    painter p;
    sheet s(1200, 700);
    p.use(s.dc.Get());
    frame f(p, nullptr, {}, [](const frame_memory&) {}, true);
    f.resize(1200, 700);
    const auto open = [&] {
        auto made = std::make_unique<list_page>();
        auto* const list = made.get();
        f.tools().open(std::move(made));
        return list;
    };
    const auto accent = [&](list_page* list) {
        f.step(at_once);
        s.draw([&] { f.draw(); });
        return list->painted;
    };
    auto* const first = open();
    first->own.raw = standard_album.on_accent;
    CHECK(accent(first) == standard_album.on_accent);
    auto* const second = open();
    CHECK(accent(second) == standard_album.raw);
    second->own.raw = standard_album.backdrop; // late
    f.step({0.1f});
    s.draw([&] { f.draw(); });
    CHECK(second->painted != standard_album.raw && second->painted != standard_album.backdrop); // on its way
    CHECK(accent(second) == standard_album.backdrop);
    f.go(-1);
    CHECK(accent(first) == standard_album.on_accent);
}

TEST(strips, "FB-Q-02: a list fades into the ground at an end where it goes on, and only there") {
    painter p;
    sheet s(200, 200);
    p.use(s.dc.Get());
    const paints c = page_paints(standard_album);
    ground g;
    scroller list;
    list.place({20, 0, 180, 200}, 1000);
    auto picture = [&] {
        g.lay(p, c, 200, 200);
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

TEST(ground_light, "The ground is flat at the top, where the caption goes on, and has the album's light below") {
    painter p;
    sheet s(800, 800);
    p.use(s.dc.Get());
    ground g;
    s.draw([&] {
        g.lay(p, page_paints(standard_album), 800, 800);
        p.ground({0, 0, 800, 800});
    });
    CHECK(std::abs(s.green(100, 0) - s.green(700, 0)) <= 1);
    CHECK(s.green(272, 352) > s.green(272, 0) + 15);
    CHECK(s.green(272, 799) < 15);
}

TEST(whole_frame, "Every state of the frame draws, on one device after another") {
    painter p;
    frame f(p, nullptr, {.queue_open = true}, [](const frame_memory&) {}, true);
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
    const paints a = page_paints(standard_album);
    paints b = a;
    b.accent = now_playing_paints(standard_now_playing).ground;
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
