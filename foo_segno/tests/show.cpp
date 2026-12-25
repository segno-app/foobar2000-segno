#include "bench.h"
#include "window/panel_window.h"

#include <string>

using namespace segno;

// The panel in a window of its own, with the stand-in for Segno: for pictures and frame times without foobar2000 and without a server
// (scripts/drive.ps1). FOO_SEGNO_TEST has the words that the component knows too, and these: signed-out; many (3,000 albums); day
// (Windows' light mode); light (another album plays); dj (a DJ plays); empty (nothing is queued); long (the playing song, an artist and the artist's albums have long names); by-year (an artist's albums in one list); slow, fails (Segno's answers); elsewhere, lost (another device
// plays, or Segno lost it); refused (Segno has signed this computer out).
namespace {

bool word(std::wstring_view w) {
    wchar_t value[99]{};
    GetEnvironmentVariableW(L"FOO_SEGNO_TEST", value, static_cast<DWORD>(std::size(value)));
    return std::wstring_view(value).find(w) != std::wstring_view::npos;
}

struct shown {
    stand_in segno{word(L"many") ? 3000 : 27, !word(L"signed-out")};
    std::shared_ptr<panel_window> content; // held during each message, as in foobar2000: a menu can still be open when the window goes
    ULONGLONG last = GetTickCount64();

    LRESULT message(HWND w, UINT m, WPARAM wp, LPARAM lp) {
        if (m == WM_CREATE) {
            const auto moves = word(L"moving") ? std::optional(true) : word(L"still") ? std::optional(false) : std::nullopt;
            content = std::make_shared<panel_window>(w, panel_options{
                .make = [&](painter& p, std::shared_ptr<post_box> box) {
                    const auto light = [] { return word(L"day") || windows_is_light(); };
                    return std::make_unique<frame>(p, segno, std::move(box), frame_host{.window = w, .memory = {.queue_open = word(L"queue")}, .light = light, .by_year = [] { return word(L"by-year"); }});
                },
                .steered = word(L"steered"), .moves = moves});
            return 0;
        }
        if (m == WM_TIMER && wp == 99) { // the stand-in's clock, not the panel's
            const auto now = GetTickCount64();
            segno.pass(static_cast<double>(now - std::exchange(last, now)) / 1000);
            return 0;
        }
        if (m == WM_DESTROY) content.reset();
        if (const auto held = content)
            if (const auto r = held->message(m, wp, lp)) return *r;
        return DefWindowProcW(w, m, wp, lp);
    }
};

LRESULT CALLBACK panel_procedure(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_NCCREATE) SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    try {
        if (auto* const s = reinterpret_cast<shown*>(GetWindowLongPtrW(w, GWLP_USERDATA))) return s->message(w, m, wp, lp);
    } catch (const std::exception& e) {
        printf("%s\n", e.what());
    }
    return DefWindowProcW(w, m, wp, lp);
}

LRESULT CALLBACK main_procedure(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_SIZE) SetWindowPos(GetWindow(w, GW_CHILD), nullptr, 0, 0, LOWORD(lp), HIWORD(lp), SWP_NOZORDER | SWP_NOACTIVATE);
    if (m == WM_SETFOCUS) SetFocus(GetWindow(w, GW_CHILD));
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcW(w, m, wp, lp);
}

} // namespace

int show_window() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1; // as foobar2000's main thread: a screen reader's calls need it
    const HCURSOR arrow = LoadCursorW(nullptr, IDC_ARROW);
    const WNDCLASSW top{.lpfnWndProc = main_procedure, .hCursor = arrow, .lpszClassName = L"foo_segno_show"};
    const WNDCLASSW panel{.style = CS_DBLCLKS, .lpfnWndProc = panel_procedure, .hCursor = arrow, .lpszClassName = L"foo_segno_panel"};
    RegisterClassW(&top);
    RegisterClassW(&panel);
    shown s;
    s.segno.refused = word(L"refused");
    if (word(L"light")) s.segno.start(0, 1, 152000, true);
    if (word(L"dj")) s.segno.play_dj("liked");
    if (word(L"empty")) s.segno.empty();
    if (word(L"long")) {
        auto& now = *s.segno.now.now;
        now.title = L"Concerto for Two Kitchens and a Borrowed Piano in D Minor: II. Adagio (Live at the Old Harbour)", now.artist = L"The Harbour Lights Chamber Orchestra and Friends of the Lighthouse", now.album = L"Everything We Played Before the Rain Came Back, Volume Two";
        for (auto& a : s.segno.all)
            if (a.artist_name == L"Tessel") a.artist_name = now.artist, a.name += L", " + now.album;
    }
    if (word(L"slow")) s.segno.delay = 1.5;
    if (word(L"fails")) s.segno.library = s.segno.pictures = s.segno.waveforms = stand_in::mood::fails;
    if (word(L"elsewhere") || word(L"lost")) s.segno.play_on("phone"), s.segno.pass(1);
    if (word(L"lost")) {
        s.segno.now.lost = live::lost_device{L"Pixel 9", device_kind::phone};
        s.segno.now.elsewhere.clear();
        s.segno.now.state = live::state::paused;
        s.segno.now.devices.erase(s.segno.now.devices.begin() + 1);
    }
    const HWND w = CreateWindowExW(0, top.lpszClassName, L"Segno", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 0, 0, 1600, 1000, nullptr, nullptr, nullptr, nullptr);
    const HWND in = CreateWindowExW(WS_EX_CONTROLPARENT, panel.lpszClassName, L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 1, 1, w, nullptr, nullptr, &s);
    SetTimer(in, 99, 15, nullptr);
    ShowWindow(w, SW_SHOWNOACTIVATE); // the first call may do what the program's starter wants
    ShowWindow(w, SW_SHOWNOACTIVATE);
    RECT r{};
    GetClientRect(w, &r);
    SetWindowPos(in, nullptr, 0, 0, r.right, r.bottom, SWP_NOZORDER);
    for (MSG m; GetMessageW(&m, nullptr, 0, 0) > 0;) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    return 0;
}