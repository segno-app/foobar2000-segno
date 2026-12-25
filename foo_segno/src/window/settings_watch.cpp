#include "window/settings_watch.h"

#include <commctrl.h>

namespace segno {

settings_watch::settings_watch(std::function<void()> changed)
    : m_changed(std::move(changed)), m_window(CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, nullptr, nullptr)) {
    if (m_window) SetWindowSubclass(m_window, procedure, 0, reinterpret_cast<DWORD_PTR>(this));
}

LRESULT CALLBACK settings_watch::procedure(HWND w, UINT m, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR self) {
    if (m == WM_SETTINGCHANGE || m == WM_SYSCOLORCHANGE) reinterpret_cast<settings_watch*>(self)->m_changed();
    return DefSubclassProc(w, m, wp, lp);
}

} // namespace segno
