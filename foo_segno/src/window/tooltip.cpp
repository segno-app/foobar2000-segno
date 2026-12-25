#include "window/tooltip.h"

#include <commctrl.h>

#include <cmath>

#pragma comment(lib, "comctl32")

namespace segno {

tooltip::~tooltip() {
    if (m_window) DestroyWindow(m_window);
}

void tooltip::show(const hint& now, float scale) {
    const auto pixels = [scale](float v) { return static_cast<LONG>(std::lround(v * scale)); };
    const RECT place{pixels(now.of.left), pixels(now.of.top), pixels(now.of.right), pixels(now.of.bottom)};
    if (now.words == m_words && (m_words.empty() || EqualRect(&place, &m_place))) return;
    if (!m_window) {
        const INITCOMMONCONTROLSEX bars{sizeof bars, ICC_BAR_CLASSES};
        InitCommonControlsEx(&bars);
        m_window = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT, CW_USEDEFAULT,
            CW_USEDEFAULT, CW_USEDEFAULT, m_panel, nullptr, nullptr, nullptr);
        if (!m_window) return;
    }
    // Another place is another tool: Windows shows no second tip for the same one. The size is the one that every version knows.
    TTTOOLINFOW tool{.cbSize = TTTOOLINFOW_V1_SIZE, .hwnd = m_panel};
    if (!m_words.empty()) SendMessageW(m_window, TTM_DELTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
    m_words = now.words;
    m_place = place;
    if (m_words.empty()) return;
    tool.rect = place;
    tool.lpszText = m_words.data();
    SendMessageW(m_window, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
    mouse(WM_MOUSEMOVE, 0, m_at); // the mouse is there already
}

void tooltip::mouse(UINT msg, WPARAM wp, LPARAM lp) {
    m_at = lp;
    if (!m_window) return;
    MSG m{.hwnd = m_panel, .message = msg, .wParam = wp, .lParam = lp};
    SendMessageW(m_window, TTM_RELAYEVENT, 0, reinterpret_cast<LPARAM>(&m));
}

} // namespace segno
