#include "window/least_size.h"

#include <commctrl.h>

#include <algorithm>
#include <utility>

namespace segno {
namespace {

SIZE size_of(const RECT& r) { return {r.right - r.left, r.bottom - r.top}; }
SIZE outer(HWND w) {
    RECT r{};
    GetWindowRect(w, &r);
    return size_of(r);
}
SIZE inner(HWND w) {
    RECT r{};
    GetClientRect(w, &r);
    return size_of(r);
}
RECT work_area(HWND w) {
    MONITORINFO i{.cbSize = sizeof i};
    GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &i);
    return i.rcWork;
}

// Snapped to a side of the screen: Windows gives its size. Windows before 10 1903 does not tell, and its headers do not name this.
bool snapped(HWND w) {
    using arranged = BOOL WINAPI(HWND);
    static const auto ask = reinterpret_cast<arranged*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "IsWindowArranged"));
    return ask && ask(w);
}

} // namespace

// The layout is a child of the window, beside its toolbars and status bar. Splitters and tabs stand between it and a panel that
// shares it, and are larger than that panel.
HWND least_size::alone_in() const {
    const HWND window = GetAncestor(m_panel, GA_ROOT);
    if (m_least.cx <= 0 || window == m_panel) return nullptr;
    for (HWND one = m_panel;;) {
        if (!(GetWindowLongPtrW(one, GWL_STYLE) & WS_VISIBLE)) return nullptr;
        const HWND in = GetAncestor(one, GA_PARENT);
        if (in == window) return window;
        const SIZE has = inner(in), takes = outer(one);
        if (!in || has.cx != takes.cx || has.cy != takes.cy) return nullptr;
        one = in;
    }
}

bool least_size::hold() {
    const HWND to = alone_in();
    if (to == m_window) return false;
    let_go();
    if (!to || !SetWindowSubclass(to, procedure, reinterpret_cast<UINT_PTR>(this), 0)) return false;
    m_window = to;
    return true;
}

void least_size::let_go() {
    if (m_window) RemoveWindowSubclass(std::exchange(m_window, nullptr), procedure, reinterpret_cast<UINT_PTR>(this));
}

// What the panel needs and what the window has around it: caption, menu, toolbars, status bar.
SIZE least_size::whole(const RECT& work) const {
    const SIZE all = outer(m_window), panel = outer(m_panel), most = size_of(work);
    const int dpi = static_cast<int>(GetDpiForWindow(m_panel));
    const auto side = [dpi](LONG around, LONG least, LONG free) { return std::min(around + MulDiv(least, dpi, 96), free); };
    return {side(all.cx - panel.cx, m_least.cx, most.cx), side(all.cy - panel.cy, m_least.cy, most.cy)};
}

void least_size::grow() {
    if (!m_window || IsIconic(m_window) || snapped(m_window)) return;
    if (!(GetWindowLongPtrW(m_window, GWL_STYLE) & WS_THICKFRAME)) return; // the user has locked its size
    const RECT work = work_area(m_window);
    const SIZE least = whole(work), now = outer(m_window), to{std::max(now.cx, least.cx), std::max(now.cy, least.cy)};
    if (to.cx == now.cx && to.cy == now.cy) return;
    RECT r{};
    GetWindowRect(m_window, &r);
    const int x = std::max(work.left, std::min(r.left, work.right - to.cx)), y = std::max(work.top, std::min(r.top, work.bottom - to.cy));
    SetWindowPos(m_window, nullptr, x, y, to.cx, to.cy, SWP_NOZORDER | SWP_NOACTIVATE);
}

LRESULT CALLBACK least_size::procedure(HWND w, UINT m, WPARAM wp, LPARAM lp, UINT_PTR self, DWORD_PTR) {
    auto* const me = reinterpret_cast<least_size*>(self); // may be gone after another message than these two
    if (m == WM_NCDESTROY) me->let_go();
    const LRESULT done = DefSubclassProc(w, m, wp, lp);
    if (m == WM_GETMINMAXINFO && !IsIconic(w) && me->alone_in() == w) {
        const SIZE least = me->whole(work_area(w));
        POINT& given = reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize;
        given = {std::max(given.x, least.cx), std::max(given.y, least.cy)};
    }
    return done;
}

} // namespace segno
