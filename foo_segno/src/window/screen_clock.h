#pragma once

#include "draw/d2d.h"

#include <atomic>
#include <thread>

namespace segno {

// Posts a message to a window at every refresh of the screen while it runs. While it rests its thread sleeps (FB-Q-01).
//
// Made, used and destroyed on the UI thread, together with the window it posts to. The thread inside is its own; it touches only
// the members marked as shared, and is over when the destructor returns.
class screen_clock {
public:
    screen_clock(HWND window, UINT message);
    ~screen_clock();
    screen_clock(const screen_clock&) = delete;
    screen_clock& operator=(const screen_clock&) = delete;

    void run(bool on);
    bool running() const { return m_on; }
    void taken() { m_waiting = false; } // the window has its message: the next one may come

private:
    void beat();

    const HWND m_window;
    const UINT m_message;
    std::atomic<bool> m_on = false, m_waiting = false, m_quit = false; // shared; m_on wakes the thread
    std::thread m_thread;                                              // last: it uses all of the above
};

} // namespace segno
