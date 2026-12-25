#pragma once

#include "bench.h"
#include "window/panel_window.h"

// A frame in a message window, where Windows' own text fields work. seen: in one that Windows shows, beside every screen.
struct frame_window {
    stand_in segno;
    segno::frame* f = nullptr;
    HWND window;
    std::unique_ptr<segno::panel_window> content;
    int shortcuts = 0, remembered = 0;

    explicit frame_window(bool seen = false, bool signed_in = true) : segno(27, signed_in) {
        const WNDCLASSW c{.lpfnWndProc = procedure, .lpszClassName = L"foo_segno_frame_test"};
        RegisterClassW(&c);
        window = CreateWindowExW(seen ? WS_EX_TOOLWINDOW : 0, c.lpszClassName, L"", seen ? WS_POPUP : 0, seen ? -30000 : 0, 0, 1400, 900, seen ? nullptr : HWND_MESSAGE, nullptr, nullptr, nullptr);
        if (seen) ShowWindow(window, SW_SHOWNOACTIVATE), ShowWindow(window, SW_SHOWNOACTIVATE); // the first call may do what the program's starter wants
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        content = std::make_unique<segno::panel_window>(window, segno::panel_options{
            .make = [this](segno::painter& p, std::shared_ptr<segno::post_box> box) {
                auto made = std::make_unique<segno::frame>(p, segno, std::move(box), window, segno::frame_memory{}, [this](const segno::frame_memory&) { ++remembered; }, [] { return false; });
                f = made.get();
                f->resize(1400, 900);
                return made;
            },
            .shortcut = [this](WPARAM) { ++shortcuts; return false; }, .steered = true, .moves = false});
        SetFocus(window);
    }
    ~frame_window() {
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        content.reset();
        DestroyWindow(window);
    }
    static LRESULT CALLBACK procedure(HWND w, UINT m, WPARAM wp, LPARAM lp) {
        if (auto* const s = reinterpret_cast<frame_window*>(GetWindowLongPtrW(w, GWLP_USERDATA)); s && s->content)
            if (const auto r = s->content->message(m, wp, lp)) return *r;
        return DefWindowProcW(w, m, wp, lp);
    }
    void settle() {
        for (int i = 0; i < 5; ++i) {
            segno.pass(0.03);
            SendMessageW(window, WM_NULL, 0, 0); // time goes on with every message
            for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);)
                if (!IsDialogMessageW(window, &m)) DispatchMessageW(&m); // as foobar2000 does: Windows takes the keys that nobody claims
        }
    }
    HWND box() const { return GetWindow(window, GW_CHILD); }
    std::wstring in_box() const {
        wchar_t words[99]{};
        GetWindowTextW(box(), words, 99);
        return words;
    }
    // A key with others held, to whoever has the keyboard, by way of the message loop.
    void key(WPARAM code, std::initializer_list<int> held = {}) {
        BYTE keys[256]{};
        for (const int k : held) keys[k] = 0x80;
        SetKeyboardState(keys);
        PostMessageW(GetFocus(), WM_KEYDOWN, code, 0);
        settle();
        const BYTE none[256]{};
        SetKeyboardState(const_cast<BYTE*>(none));
    }
    void type(const wchar_t* words) { // in place of what is there
        key('F', {VK_CONTROL});
        for (; *words; ++words) SendMessageW(GetFocus(), WM_CHAR, static_cast<WPARAM>(*words), 0), settle();
    }
};
