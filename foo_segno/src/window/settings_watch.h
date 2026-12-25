#pragma once

#include "draw/d2d.h"

#include <functional>

namespace segno {

// Says when Windows' colours, its light or dark mode, or its animations change. Windows tells only top-level windows, and the one
// around the panel does not pass it on: so this is a hidden one.
//
// UI thread only; belongs to panel_window.
class settings_watch {
public:
    explicit settings_watch(std::function<void()> changed);
    ~settings_watch() { DestroyWindow(m_window); }
    settings_watch(const settings_watch&) = delete;
    settings_watch& operator=(const settings_watch&) = delete;

private:
    static LRESULT CALLBACK procedure(HWND w, UINT m, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR self);

    const std::function<void()> m_changed;
    const HWND m_window;
};

} // namespace segno
