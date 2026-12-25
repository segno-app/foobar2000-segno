#pragma once

#include "ui/post_box.h"
#include "ui/root.h"
#include "window/automation.h"
#include "window/caption.h"
#include "window/least_size.h"
#include "window/screen_clock.h"
#include "window/settings_watch.h"
#include "window/surface.h"
#include "window/tooltip.h"

namespace segno {

struct panel_options {
    std::function<std::unique_ptr<root>(painter&, std::shared_ptr<post_box>)> make; // what the window shows
    std::function<bool(WPARAM key)> shortcut; // a key for foobar2000; true: it was one of its shortcuts
    std::function<bool()> leave;              // gives the keyboard to the next panel; false: there is none
    SIZE least{};                             // logical pixels; the window gets no smaller while it holds only this (FB-UI-11)
    // For scripts/drive.ps1 and the unit tests, which steer the panel with posted messages: the real mouse does not matter then,
    // and the window's properties "frames" and "spent" count what was drawn and the microseconds it took.
    bool steered = false;
    std::optional<bool> moves; // with or without movements, whatever Windows says: it has them off in a Remote Desktop session
};

// Connects a window with what it shows: messages in, pictures out, and time. It knows nothing of foobar2000 or Columns UI.
//
// UI thread only. Made in WM_CREATE. A key or a click can destroy the window (a layout change, Exit), so its owner holds a second
// reference while message() runs and drops its own in WM_DESTROY. message() can throw what a page throws; the window procedure has to
// catch it.
class panel_window {
public:
    panel_window(HWND window, panel_options options);
    ~panel_window() { m_box->close(); }
    panel_window(const panel_window&) = delete;
    panel_window& operator=(const panel_window&) = delete;

    std::optional<LRESULT> message(UINT msg, WPARAM wp, LPARAM lp); // nothing: not used
    void settings_changed(); // Windows' or the component's own: colours, movement and lists

private:
    std::optional<LRESULT> handle(UINT msg, WPARAM wp, LPARAM lp);
    void act(const std::function<void()>& what); // for a screen reader
    float pass_time();   // since the last call, given to what is shown
    void show();         // the next frame, now
    void wake();         // something changed: draw at the next refresh. message() has let the time pass before
    void wait(float seconds);
    bool can_be_seen() const;
    bool draw();
    void read_settings();
    void count(LARGE_INTEGER from);
    bool key(WPARAM code, bool again);
    bool open_menu(std::optional<LPARAM> screen); // false: there is none here
    void mouse_moved(point at);

    const HWND m_window;
    const panel_options m_options;
    const std::shared_ptr<post_box> m_box;
    painter m_painter; // before what uses it
    surface m_surface;
    const std::unique_ptr<root> m_root;
    automation m_automation;
    caption m_caption;
    least_size m_least;
    tooltip m_tooltip;
    const settings_watch m_watch;
    LARGE_INTEGER m_last{};
    bool m_still = false; // Windows' animations are off (FB-UI-07)
    bool m_showing = false, m_woken = false, m_tracking = false;
    LONG_PTR m_frames = 0, m_spent = 0;
    screen_clock m_clock; // last: it posts to this window until it ends
};

} // namespace segno
