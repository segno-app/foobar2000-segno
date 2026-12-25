#include "draw/ground.h"
#include "list_page.h"
#include "test.h"
#include "ui/root.h"
#include "window/least_size.h"
#include "window/panel_window.h"

#include <commctrl.h>
#include <dwmapi.h>

#include <stdexcept>
#include <thread>

using namespace segno;

// A single part as a panel of its own (FB-UI-09).
struct lone_part : root {
    list_page& list;
    std::function<void()>& meanwhile;
    paints c = neutral_paints(false);
    lone_part(painter& p, list_page& l, std::function<void()>& m) : root(p), list(l), meanwhile(m) {}
    void resize(float w, float h) override { list.place({0, 0, w, h}); }
    float step(passed t) override { return step_parts(t, parts()); }
    void draw() override {
        m_painter.stand_on(c.ground);
        m_painter.ground(list.area());
        list.draw(m_painter, c);
        if (const auto once = std::exchange(meanwhile, {})) once();
    }
    const paints& colours() const override { return c; }
    void windows_colours_changed() override { ++list.recoloured; }
    std::vector<part*> parts() override { return {&list}; }
};

// Real windows, beside every screen so that nobody is disturbed: Windows shows and minimises them all the same.
struct main_window {
    HWND window = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_OVERLAPPEDWINDOW, -30000, -30000, 600, 500, nullptr, nullptr, nullptr, nullptr);
    main_window() {
        ShowWindow(window, SW_SHOWNOACTIVATE); // the first call may do what the program's starter wants
        ShowWindow(window, SW_SHOWNOACTIVATE);
    }
    ~main_window() { DestroyWindow(window); }
};
static void pump(DWORD ms) {
    const ULONGLONG end = GetTickCount64() + ms;
    for (ULONGLONG now; (now = GetTickCount64()) < end;) {
        MsgWaitForMultipleObjects(0, nullptr, FALSE, static_cast<DWORD>(end - now), QS_ALLINPUT);
        for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) DispatchMessageW(&m);
    }
}

// Without a screen, as in a Remote Desktop session that was left, Windows asks for no picture, and the panel only looks now and then
// whether there is one again. What needs one is not checked then.
static bool screen() {
    static const bool there = [] {
        const main_window w;
        surface s(w.window);
        for (int i = 0; i < 2; ++i) CHECK(s.begin() && s.end());
        if (s.unseen()) printf("No screen is connected: some checks with a real window are left out\n");
        return !s.unseen();
    }();
    return there;
}

struct lone_panel {
    list_page list;
    std::shared_ptr<post_box> box;
    std::function<void()> meanwhile; // once, while it draws
    std::unique_ptr<panel_window> content;
    HWND window;

    lone_panel(HWND in, int top, int high, SIZE least = {}) {
        const WNDCLASSW c{.lpfnWndProc = procedure, .lpszClassName = L"foo_segno_test"};
        RegisterClassW(&c);
        RECT r{};
        GetClientRect(in, &r);
        window = CreateWindowExW(0, c.lpszClassName, L"", WS_CHILD, 0, top, r.right, high, in, nullptr, nullptr, nullptr);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        content = std::make_unique<panel_window>(window, panel_options{
            .make = [this](painter& p, std::shared_ptr<post_box> b) { box = std::move(b); return std::make_unique<lone_part>(p, list, meanwhile); },
            .least = least, .steered = true, .moves = true});
        ShowWindow(window, SW_SHOW);
    }
    ~lone_panel() {
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        content.reset();
        DestroyWindow(window);
    }
    static LRESULT CALLBACK procedure(HWND w, UINT m, WPARAM wp, LPARAM lp) {
        try {
            if (auto* const p = reinterpret_cast<lone_panel*>(GetWindowLongPtrW(w, GWLP_USERDATA)); p && p->content)
                if (const auto r = p->content->message(m, wp, lp)) return *r;
        } catch (const std::exception&) {}
        return DefWindowProcW(w, m, wp, lp);
    }
    // How many frames are drawn in this time.
    long long frames(DWORD ms) const {
        const auto before = GetPropW(window, L"frames");
        pump(ms);
        return reinterpret_cast<LONG_PTR>(GetPropW(window, L"frames")) - reinterpret_cast<LONG_PTR>(before);
    }
    void scroll() const { // a movement and the scroll bar's time
        SendMessageW(window, WM_MOUSEMOVE, 0, MAKELPARAM(50, 50));
        SendMessageW(window, WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA), 0);
    }
};

TEST(panel_rests, "FB-Q-01, FB-UI-09: a lone part in a real window is drawn while it moves, and not at all at rest") {
    const main_window w;
    const lone_panel p(w.window, 0, 300);
    CHECK(p.frames(500) > 0);
    CHECK(p.frames(300) == 0);
    p.scroll();
    CHECK(p.frames(900) > 5);
    CHECK(near_to(p.list.scroll.y(), 3 * list_page::row, 0.2f) && p.list.pointed >= 3);
    pump(1500); // the scroll bar's rest and its way out
    CHECK(p.list.scroll.bar_seen() == 0 || !screen());
    CHECK(p.frames(300) == 0);
}

// To the top-level windows of this thread, as Windows sends it to those of all programs.
static void broadcast(UINT m) {
    EnumThreadWindows(GetCurrentThreadId(), [](HWND w, LPARAM what) {
        SendMessageW(w, static_cast<UINT>(what), 0, 0);
        return TRUE;
    }, static_cast<LPARAM>(m));
}

TEST(panel_settings, "FB-UI-02: a panel hears at once that Windows' colours or its light mode change, though Windows tells only top-level windows") {
    const main_window w;
    {
        const lone_panel p(w.window, 0, 300);
        const int before = p.list.recoloured;
        broadcast(WM_SETTINGCHANGE);
        CHECK(p.list.recoloured == before + 1);
        broadcast(WM_SYSCOLORCHANGE);
        CHECK(p.list.recoloured == before + 2);
        CHECK(!screen() || p.frames(300) > 0);
    }
    broadcast(WM_SETTINGCHANGE); // nobody hears it any more
}

TEST(panel_unseen, "FB-Q-01: a panel that is hidden or minimised draws nothing, and what it shows goes on without it") {
    const main_window w;
    const lone_panel p(w.window, 0, 300);
    pump(500);
    float y = 0;
    const auto unseen = [&] {
        p.scroll();
        int got = 0;
        p.box->post(p.list.alive(), [&] { ++got; });
        const bool none = p.frames(300) == 0;
        CHECK(got == 1 && p.list.scroll.y() == (y += 3 * list_page::row));
        return none;
    };
    ShowWindow(p.window, SW_HIDE);
    CHECK(unseen());
    ShowWindow(p.window, SW_SHOW);
    CHECK(p.frames(300) > 0);
    ShowWindow(w.window, SW_HIDE); // as behind another tab, with the panel inside a splitter
    CHECK(unseen());
    ShowWindow(w.window, SW_SHOWNOACTIVATE);
    CHECK(p.frames(300) > 0 || !screen());
    ShowWindow(w.window, SW_SHOWMINNOACTIVE);
    CHECK(unseen());
    ShowWindow(w.window, SW_SHOWNOACTIVATE);
    CHECK(p.frames(300) > 0 || !screen());
}

TEST(panel_post, "Something that arrives from another thread brings a frame, also after a letter that throws") {
    const main_window w;
    lone_panel p(w.window, 0, 300);
    pump(500);
    p.box->post(p.list.alive(), [] { throw std::runtime_error("test"); });
    pump(100);
    std::thread([&, page = p.list.alive()] { p.box->post(page, [&] { p.list.scroll.go(400); }); }).join();
    for (int i = 0; i < 100 && p.list.scroll.y() == 0; ++i) pump(5);
    CHECK(p.list.scroll.y() > 0 && p.list.scroll.y() < 390); // the rest before it is not its first step
    CHECK(p.frames(1000) > 5 && near_to(p.list.scroll.y(), 400, 0.2f));
}

TEST(panel_post_drawing, "What arrives while a picture is made, such as a cover, brings another one") {
    const main_window w;
    lone_panel p(w.window, 0, 300);
    CHECK(p.frames(500) > 0 && p.frames(300) == 0);
    p.meanwhile = [&] {
        p.box->post(p.list.alive(), [&] { p.list.scroll.jump(400); });
        for (MSG m; PeekMessageW(&m, p.window, 0, 0, PM_REMOVE);) DispatchMessageW(&m); // as Windows can do in some of its calls
    };
    InvalidateRect(p.window, nullptr, FALSE);
    CHECK(p.frames(500) > 1);
}

TEST(tooltip_one, "Design guide §8: Windows' tooltip has the words of the place under the mouse, and none where there are none") {
    const main_window w;
    tooltip t(w.window);
    t.mouse(WM_MOUSEMOVE, 0, MAKELPARAM(20, 20));
    const auto of_tip = [&](UINT message, LPARAM l = 0) {
        HWND found = nullptr;
        EnumThreadWindows(GetCurrentThreadId(), [](HWND one, LPARAM out) {
            wchar_t name[32]{};
            GetClassNameW(one, name, 32);
            if (std::wstring_view(name) == TOOLTIPS_CLASSW) *reinterpret_cast<HWND*>(out) = one;
            return TRUE;
        }, reinterpret_cast<LPARAM>(&found));
        return found ? SendMessageW(found, message, 0, l) : -1;
    };
    CHECK(of_tip(TTM_GETTOOLCOUNT) == -1);
    for (const wchar_t* words : {L"Back", L"Menu"}) {
        t.show({words, {10, 10, 40, 40}}, 2);
        wchar_t seen[80]{};
        TTTOOLINFOW tool{.cbSize = TTTOOLINFOW_V1_SIZE, .hwnd = w.window, .lpszText = seen};
        of_tip(TTM_GETTOOLINFOW, reinterpret_cast<LPARAM>(&tool));
        of_tip(TTM_GETTEXTW, reinterpret_cast<LPARAM>(&tool));
        CHECK(of_tip(TTM_GETTOOLCOUNT) == 1 && std::wstring_view(seen) == words && tool.rect.right == 80);
    }
    t.show({}, 2);
    CHECK(of_tip(TTM_GETTOOLCOUNT) == 0);
}

static bool dark(const main_window& w) {
    BOOL on = FALSE;
    CHECK(SUCCEEDED(DwmGetWindowAttribute(w.window, DWMWA_USE_IMMERSIVE_DARK_MODE, &on, sizeof on)));
    return on;
}
// With the panel's next frame, however long that takes.
static bool gets_dark(const main_window& w, bool on = true) {
    for (int i = 0; i < 100 && dark(w) != on; ++i) pump(50);
    return dark(w) == on;
}

TEST(caption_shared, "The caption has a panel's colours while one is shown that fills the window's width, and is as before after the last") {
    const main_window w;
    CHECK(!dark(w));
    {
        const lone_panel lower(w.window, 200, 200);
        CHECK(gets_dark(w));
        {
            const lone_panel upper(w.window, 0, 200);
            for (int i = 0; i < 100 && !GetPropW(upper.window, L"frames"); ++i) pump(50);
        }
        CHECK(dark(w)); // the lower one's wish holds without another frame
        ShowWindow(lower.window, SW_HIDE);
        CHECK(!dark(w));
        ShowWindow(lower.window, SW_SHOW);
        CHECK(gets_dark(w));
        SetWindowPos(lower.window, nullptr, 0, 0, 100, 200, SWP_NOMOVE | SWP_NOZORDER);
        CHECK(gets_dark(w, false));
        SetWindowPos(lower.window, nullptr, 0, 0, 600, 200, SWP_NOMOVE | SWP_NOZORDER);
        CHECK(gets_dark(w));
    }
    CHECK(!dark(w));
}

// ---- The smallest window ----------------------------------------------------------------------------------------------

namespace {

constexpr SIZE least{500, 300};

// As in foobar2000: a layout below a toolbar of 40 pixels, and panels in the layout.
struct layout_window : main_window {
    HWND layout = child(window, 0);
    const LONG_PTR procedure = GetWindowLongPtrW(window, GWLP_WNDPROC);
    layout_window() { lay(); }
    static HWND child(HWND in, int left) { return CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE, left, 0, 10, 10, in, nullptr, nullptr, nullptr); }
    void lay() const {
        RECT r{};
        GetClientRect(window, &r);
        SetWindowPos(layout, nullptr, 0, 40, r.right, r.bottom - 40, SWP_NOZORDER);
    }
    void fill(HWND panel, int share = 1) const {
        RECT r{};
        GetClientRect(layout, &r);
        SetWindowPos(panel, nullptr, 0, 0, r.right / share, r.bottom, SWP_NOZORDER);
    }
    SIZE limit() const {
        MINMAXINFO i{.ptMinTrackSize = {111, 22}};
        SendMessageW(window, WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&i));
        return {i.ptMinTrackSize.x, i.ptMinTrackSize.y};
    }
    // The panel's room in the smallest window, in logical pixels.
    SIZE room() const {
        RECT all{}, r{};
        GetWindowRect(window, &all), GetClientRect(window, &r);
        const int dpi = static_cast<int>(GetDpiForWindow(window));
        const SIZE to = limit();
        return {MulDiv(to.cx - (all.right - all.left - r.right), 96, dpi), MulDiv(to.cy - (all.bottom - all.top - r.bottom) - 40, 96, dpi)};
    }
    bool free() const { return limit().cx == 111 && limit().cy == 22; }
    bool left() const { return free() && GetWindowLongPtrW(window, GWLP_WNDPROC) == procedure; } // nobody stands in its messages
    SIZE size() const {
        RECT r{};
        GetWindowRect(window, &r);
        return {r.right - r.left, r.bottom - r.top};
    }
    SIZE sized(int wide, int high) const {
        SetWindowPos(window, nullptr, 0, 0, wide, high, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        return size();
    }
};
bool same(SIZE a, SIZE b) { return a.cx == b.cx && a.cy == b.cy; }

} // namespace

TEST(least_held, "FB-UI-11: the window gets no smaller than its only panel needs, and what is asked of it otherwise stays") {
    const layout_window w;
    const HWND panel = w.child(w.layout, 0);
    w.fill(panel);
    least_size held(panel, least);
    CHECK(w.free());
    CHECK(held.hold() && !held.hold());
    CHECK(same(w.room(), least));
    const SIZE smallest = w.limit(); // the panels do not follow the window here
    CHECK(same(w.sized(50, 50), smallest) && same(w.sized(800, 600), {800, 600}));
    held.let_go();
    CHECK(w.left() && w.sized(300, 200).cx == 300);
}

TEST(least_on_screen, "FB-UI-11: on a screen with less room the window need not get larger than that room") {
    const layout_window w;
    const HWND panel = w.child(w.layout, 0);
    w.fill(panel);
    least_size held(panel, {9999, 9999});
    CHECK(held.hold());
    MONITORINFO i{.cbSize = sizeof i};
    GetMonitorInfoW(MonitorFromWindow(w.window, MONITOR_DEFAULTTONEAREST), &i);
    CHECK(same(w.limit(), {i.rcWork.right - i.rcWork.left, i.rcWork.bottom - i.rcWork.top}));
}

TEST(least_shared, "FB-UI-11: beside another panel, behind a tab and while it is hidden a panel holds nothing") {
    const layout_window w;
    const HWND panel = w.child(w.layout, 0);
    w.fill(panel);
    least_size held(panel, least);
    CHECK(held.hold());
    w.fill(panel, 2); // a second one got half of the splitter
    CHECK(w.free() && !held.hold() && w.left());
    w.fill(panel);
    CHECK(w.free() && held.hold() && !w.free());
    ShowWindow(w.layout, SW_HIDE); // nobody tells the panel
    CHECK(w.free());
    ShowWindow(w.layout, SW_SHOW);
    CHECK(!w.free());
    ShowWindow(panel, SW_HIDE);
    CHECK(w.free());
}

TEST(least_two, "FB-UI-11: of two panels each lets go only for itself, and a window that closes first leaves nothing behind") {
    auto w = std::make_unique<layout_window>();
    const HWND panels[] = {w->child(w->layout, 0), w->child(w->layout, 0)};
    for (const HWND p : panels) w->fill(p);
    least_size other(panels[1], least);
    {
        least_size one(panels[0], {400, 400});
        CHECK(one.hold() && other.hold());
        CHECK(same(w->room(), {500, 400}));
    }
    CHECK(same(w->room(), least));
    w.reset();
    CHECK(!other.hold());
}

TEST(least_grows, "FB-UI-11: a window that is too small when the panel comes grows once, and not one that the user has locked, minimised or maximised") {
    const layout_window w;
    const HWND panel = w.child(w.layout, 0);
    const SIZE before = w.sized(300, 200);
    w.lay(), w.fill(panel);
    least_size held(panel, least);
    CHECK(held.hold());
    const LONG_PTR style = GetWindowLongPtrW(w.window, GWL_STYLE);
    SetWindowLongPtrW(w.window, GWL_STYLE, style & ~WS_THICKFRAME);
    held.grow();
    CHECK(same(w.size(), before));
    SetWindowLongPtrW(w.window, GWL_STYLE, style);
    const SIZE smallest = w.limit(); // the panel does not follow the window here
    held.grow();
    CHECK(same(w.size(), smallest) && smallest.cx > before.cx);
    ShowWindow(w.window, SW_SHOWMAXIMIZED);
    const SIZE largest = w.size();
    held.grow();
    CHECK(IsZoomed(w.window) && same(w.size(), largest));
    ShowWindow(w.window, SW_SHOWMINNOACTIVE);
    held.grow();
    CHECK(IsIconic(w.window) && w.free()); // what a minimised window has around the panel says nothing
}

TEST(least_panel, "FB-UI-11: a panel that is shown grows its window, holds it, and lets go when it is hidden and when it ends") {
    const layout_window w;
    w.sized(300, 200), w.lay();
    {
        const lone_panel p(w.layout, 0, 10, least);
        CHECK(w.free());
        w.fill(p.window);
        pump(100);
        CHECK(!w.free() && w.size().cx > 300 && w.sized(1, 1).cx > 300);
        w.lay(), w.fill(p.window);
        ShowWindow(p.window, SW_HIDE);
        CHECK(w.left());
        ShowWindow(p.window, SW_SHOW);
        pump(100);
        CHECK(!w.free());
    }
    CHECK(w.left());
}
