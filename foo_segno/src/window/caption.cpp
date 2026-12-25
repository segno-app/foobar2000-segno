#include "window/caption.h"

#include <dwmapi.h>

#include <map>
#include <utility>
#include <vector>

namespace segno {
namespace {

std::vector<caption*> wishes;
std::map<HWND, BOOL> coloured; // the windows that have our colours, and whether their caption was dark before

template <class T>
void set(HWND window, DWORD what, T value) { DwmSetWindowAttribute(window, what, &value, sizeof value); }

LONG top_of(HWND window) {
    RECT r{};
    GetWindowRect(window, &r);
    return r.top;
}

} // namespace

void caption::show(const caption_colours& c) {
    const HWND window = GetAncestor(m_panel, GA_ROOT);
    RECT panel{}, all{};
    GetClientRect(m_panel, &panel);
    GetClientRect(window, &all);
    if (panel.right < all.right) return hide();
    if (window == m_window && c == m_wish) return;
    if (window != m_window) hide();
    if (!m_window) wishes.push_back(this);
    m_window = window;
    m_wish = c;
    settle(window);
}

void caption::hide() {
    if (!m_window) return;
    std::erase(wishes, this);
    settle(std::exchange(m_window, nullptr));
}

void caption::settle(HWND window) {
    const caption* highest = nullptr;
    for (const caption* w : wishes)
        if (w->m_window == window && (!highest || top_of(w->m_panel) < top_of(highest->m_panel))) highest = w;
    if (highest) {
        if (!coloured.contains(window)) {
            BOOL dark = FALSE;
            DwmGetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark);
            coloured[window] = dark;
        }
        const caption_colours& c = highest->m_wish;
        set<BOOL>(window, DWMWA_USE_IMMERSIVE_DARK_MODE, c.dark);
        set(window, DWMWA_CAPTION_COLOR, c.ground);
        set(window, DWMWA_BORDER_COLOR, c.ground);
        set(window, DWMWA_TEXT_COLOR, c.ink);
    } else if (const auto was = coloured.extract(window)) {
        set<BOOL>(window, DWMWA_USE_IMMERSIVE_DARK_MODE, was.mapped());
        for (const DWORD what : {DWMWA_CAPTION_COLOR, DWMWA_BORDER_COLOR, DWMWA_TEXT_COLOR}) set<COLORREF>(window, what, DWMWA_COLOR_DEFAULT);
    }
}

} // namespace segno
