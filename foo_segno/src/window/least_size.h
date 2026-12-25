#pragma once

#include "draw/d2d.h"

namespace segno {

// Keeps the window that holds the panel large enough for it, while nothing else shares that window's layout (FB-UI-11). Columns UI
// asks no panel for its limits, so the window itself has to give another answer: this stands in its chain of messages, passes
// everything on, and only ever raises the smallest size.
//
// UI thread only; belongs to panel_window.
class least_size {
public:
    least_size(HWND panel, SIZE least) : m_panel(panel), m_least(least) {} // the panel's, in logical pixels; {}: none
    ~least_size() { let_go(); }
    least_size(const least_size&) = delete;
    least_size& operator=(const least_size&) = delete;

    bool hold(); // whenever the panel is shown or changes its size. True: it holds from now on, so grow() has to follow, but not at once
    void grow(); // a window that is too small already
    void let_go();

private:
    static LRESULT CALLBACK procedure(HWND w, UINT m, WPARAM wp, LPARAM lp, UINT_PTR self, DWORD_PTR);
    HWND alone_in() const; // the window whose layout has only this panel, or null
    SIZE whole(const RECT& work) const; // the smallest window, in pixels

    const HWND m_panel;
    const SIZE m_least;
    HWND m_window = nullptr; // the one that is held
};

} // namespace segno
