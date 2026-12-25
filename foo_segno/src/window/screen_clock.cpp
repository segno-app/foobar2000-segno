#include "window/screen_clock.h"

#include <dwmapi.h>

namespace segno {

screen_clock::screen_clock(HWND window, UINT message) : m_window(window), m_message(message), m_thread([this] { beat(); }) {}

screen_clock::~screen_clock() {
    m_quit = true;
    run(true);
    m_thread.join();
}

void screen_clock::run(bool on) {
    if (m_on.exchange(on) != on) m_on.notify_one();
}

void screen_clock::beat() {
    ULONGLONG timed_until = 0; // a timer sets the pace until then
    while (true) {
        m_on.wait(false);
        if (m_quit) return;
        // Without a connected screen DwmFlush fails, or comes back at once or only a few times a second.
        const ULONGLONG before = GetTickCount64();
        if (before < timed_until) {
            Sleep(15);
        } else {
            const bool failed = FAILED(DwmFlush());
            const ULONGLONG took = GetTickCount64() - before;
            if (failed || took > 60) timed_until = before + 2000;
            else if (took == 0) Sleep(2);
        }
        if (m_on && !m_waiting.exchange(true)) PostMessageW(m_window, m_message, 0, 0);
    }
}

} // namespace segno
