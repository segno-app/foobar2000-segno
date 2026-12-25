#include "window/panel_window.h"

#include "ui/keys.h"
#include "window/popup_menu.h"

#include <windowsx.h>

#include <cmath>

namespace segno {
namespace {

constexpr UINT msg_refresh = WM_APP + 1, msg_post = WM_APP + 2, msg_grow = WM_APP + 3;
constexpr UINT_PTR timer_pause = 1;
constexpr float look_again = 1; // seconds, while nothing can be drawn or no screen shows it

double seconds(LONGLONG ticks) {
    static const double each = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return 1.0 / static_cast<double>(f.QuadPart);
    }();
    return static_cast<double>(ticks) * each;
}
LARGE_INTEGER ticks() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t;
}

} // namespace

panel_window::panel_window(HWND window, panel_options options)
    : m_window(window), m_options(std::move(options)),
      m_box(std::make_shared<post_box>([window] { PostMessageW(window, msg_post, 0, 0); })), m_surface(window),
      m_root(m_options.make(m_painter, m_box)), m_automation(window, *m_root, [this](const std::function<void()>& what) { act(what); }),
      m_caption(window), m_least(window, m_options.least), m_tooltip(window), m_watch([this] { settings_changed(); }), m_last(ticks()), m_clock(window, msg_refresh) {
    read_settings();
    m_root->keyboard(false); // until the window gets it
}

void panel_window::read_settings() {
    BOOL moves = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0);
    m_still = !m_options.moves.value_or(moves != FALSE);
}
void panel_window::settings_changed() {
    read_settings();
    m_root->windows_colours_changed();
    wake();
}

// ---- Time -------------------------------------------------------------------------------------------------------------

float panel_window::pass_time() {
    const LARGE_INTEGER now = ticks();
    const auto passed = static_cast<float>(seconds(now.QuadPart - std::exchange(m_last, now).QuadPart));
    return m_root->step({passed, m_still || !can_be_seen()});
}

void panel_window::wake() {
    m_woken = true;
    if (can_be_seen()) m_clock.run(true);
}

void panel_window::wait(float pause) {
    m_clock.run(pause <= 0);
    if (pause > 0 && pause < never) SetTimer(m_window, timer_pause, static_cast<UINT>(std::ceil(pause * 1000)), nullptr);
    else KillTimer(m_window, timer_pause);
}

bool panel_window::can_be_seen() const {
    RECT r{};
    return IsWindowVisible(m_window) && !IsIconic(GetAncestor(m_window, GA_ROOT)) && GetClientRect(m_window, &r) && !IsRectEmpty(&r);
}

void panel_window::show() {
    if (m_showing) return; // showing a picture can bring in another message
    m_showing = true;
    m_woken = false;
    const struct ended { // also when a page throws
        bool& showing;
        ~ended() { showing = false; }
    } at_end{m_showing};
    const LARGE_INTEGER from = ticks();
    const float next = pass_time();
    if (!can_be_seen()) {
        wait(never);
    } else {
        if (m_least.hold()) PostMessageW(m_window, msg_grow, 0, 0);
        const bool done = draw() || draw(); // the second time on a new device, when the last one was lost
        // What came with another message meanwhile is not in this picture.
        wait(m_woken ? 0 : !done || m_surface.unseen() ? std::min(next, look_again) : next);
        if (m_options.steered) count(from);
    }
}

bool panel_window::draw() {
    auto* dc = m_surface.begin();
    m_painter.use(dc);
    if (!dc) return false;
    m_root->resize(m_surface.size().width, m_surface.size().height);
    m_root->draw();
    if (!m_surface.end()) {
        m_painter.use(nullptr);
        return false;
    }
    m_caption.show(m_root->caption());
    m_tooltip.show(m_root->tip(), m_painter.scale());
    return true;
}

void panel_window::count(LARGE_INTEGER from) {
    ++m_frames;
    m_spent += static_cast<LONG_PTR>(seconds(ticks().QuadPart - from.QuadPart) * 1e6);
    SetPropW(m_window, L"frames", reinterpret_cast<HANDLE>(m_frames));
    SetPropW(m_window, L"spent", reinterpret_cast<HANDLE>(m_spent));
}

// ---- Messages ---------------------------------------------------------------------------------------------------------

std::optional<LRESULT> panel_window::message(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_GETOBJECT) return m_automation.asked(wp, lp);
    const auto done = handle(msg, wp, lp);
    m_automation.follow(msg == WM_KEYDOWN);
    return done;
}

void panel_window::act(const std::function<void()>& what) {
    if (!m_clock.running() && !m_showing) pass_time(); // as before a message
    what();
    wake();
    m_automation.follow(true);
}

std::optional<LRESULT> panel_window::handle(UINT msg, WPARAM wp, LPARAM lp) {
    const float scale = static_cast<float>(GetDpiForWindow(m_window)) / 96;
    const point at{static_cast<float>(GET_X_LPARAM(lp)) / scale, static_cast<float>(GET_Y_LPARAM(lp)) / scale}; // for the mouse's messages

    // The rest until now is over before anything new begins: otherwise a movement would start with all of it as its first step.
    if (!m_clock.running() && !m_showing) pass_time(); // its answer is not lost: a pause that ends has its timer

    if (msg >= WM_MOUSEMOVE && msg <= WM_LBUTTONUP) m_tooltip.mouse(msg, wp, lp);
    switch (msg) {
    case msg_refresh:
        m_clock.taken();
        if (m_clock.running()) show();
        return 0;
    case msg_post:
        m_box->deliver();
        wake();
        return 0;
    case msg_grow: m_least.grow(); return 0;
    case WM_TIMER:
        if (wp != timer_pause) return {};
        KillTimer(m_window, timer_pause);
        if (m_surface.unseen() && !m_surface.can_be_seen()) wait(look_again);
        else show();
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT:
        ValidateRect(m_window, nullptr);
        show();
        return 0;
    case WM_SIZE:
    case WM_DPICHANGED_AFTERPARENT: show(); return 0; // at once, so that the picture keeps up with the window's edge
    case WM_SHOWWINDOW:
        if (wp) m_clock.run(true); // it is not visible yet
        else {
            wait(never);
            m_caption.hide();
            m_least.let_go();
        }
        return {};

    case WM_SETCURSOR:
        if (LOWORD(lp) != HTCLIENT || !m_root->resizing()) return {};
        SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
        return TRUE;
    case WM_MOUSEMOVE: mouse_moved(at); return 0;
    case WM_MOUSELEAVE:
        m_tracking = false;
        m_root->pointer({});
        wake();
        return 0;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        SetFocus(m_window);
        SetCapture(m_window);
        m_root->press(at, {msg == WM_LBUTTONDBLCLK, held(VK_CONTROL), held(VK_SHIFT)});
        wake();
        return 0;
    case WM_LBUTTONUP:
        m_root->release(at);
        if (GetCapture() == m_window) ReleaseCapture();
        wake();
        return 0;
    case WM_CAPTURECHANGED: // taken away in mid-press: nothing happens
        m_root->cancel_press();
        wake();
        return 0;
    case WM_MOUSEWHEEL:
        m_root->wheel(static_cast<float>(GET_WHEEL_DELTA_WPARAM(wp)) / WHEEL_DELTA);
        wake();
        return 0;
    case WM_XBUTTONUP:
        m_root->go(GET_XBUTTON_WPARAM(wp) == XBUTTON1 ? -1 : 1);
        wake();
        return TRUE;

    case WM_CONTEXTMENU: return open_menu(lp == -1 ? std::nullopt : std::optional(lp)) ? std::optional<LRESULT>(0) : std::nullopt;

    case WM_COMMAND: // letters came into a text field
        if (lp) SendMessageW(reinterpret_cast<HWND>(lp), msg, wp, lp); // it does with them what it has to
        wake();
        return {};
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: return SendMessageW(reinterpret_cast<HWND>(lp), msg, wp, lp); // a text field knows its own colours

    case WM_GETDLGCODE: return DLGC_WANTALLKEYS;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN: return key(wp, (HIWORD(lp) & KF_REPEAT) != 0) ? std::optional<LRESULT>(0) : std::nullopt;
    case WM_SETFOCUS:
        m_root->keyboard(true);
        // From another panel; not when a text field in this one gives it back.
        if (held(VK_TAB) && !held(VK_MENU) && !IsChild(m_window, reinterpret_cast<HWND>(wp))) m_root->enter(held(VK_SHIFT));
        wake();
        return 0;
    case WM_KILLFOCUS:
        m_root->keyboard(false);
        wake();
        return 0;
    case WM_ENTERMENULOOP: // a menu has it for a while (window/popup_menu.h)
    case WM_EXITMENULOOP:
        m_root->menu_open(msg == WM_ENTERMENULOOP);
        m_root->keyboard(msg == WM_EXITMENULOOP && GetFocus() == m_window);
        wake();
        return 0;
    default: return {};
    }
}

// Windows says it for the right button, the Menu key and Shift+F10 (FB-UI-05). Without a place it is one of the keys.
bool panel_window::open_menu(std::optional<LPARAM> screen) {
    const float scale = static_cast<float>(GetDpiForWindow(m_window)) / 96;
    std::optional<point> at;
    if (screen) {
        POINT p{GET_X_LPARAM(*screen), GET_Y_LPARAM(*screen)};
        ScreenToClient(m_window, &p);
        at = point{static_cast<float>(p.x) / scale, static_cast<float>(p.y) / scale};
        SetFocus(m_window);
    }
    const menu made = m_root->menu_at(at);
    wake();
    if (made.empty()) return false;
    POINT p{std::lround(at->x * scale), std::lround(at->y * scale)};
    ClientToScreen(m_window, &p);
    const auto chosen = show_menu(m_window, {p.x, p.y, p.x, p.y}, opens::at, made, m_root->colours(), !screen);
    if (chosen) chosen();
    wake();
    return true;
}

void panel_window::mouse_moved(point at) {
    if (!m_tracking && !m_options.steered) {
        TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, m_window, 0};
        m_tracking = TrackMouseEvent(&t) != 0;
    }
    m_root->pointer(at);
    wake();
}

// First what has the keyboard, then the panel's own keys, which its tooltips and menus name, then foobar2000's shortcuts (FB-UI-06).
bool panel_window::key(WPARAM code, bool again) {
    if (alt_gr()) return false;
    key_press k = key_now(code);
    k.again = again;
    wake();
    if (code == VK_TAB && !k.ctrl && !k.alt) {
        // At the last stop the next panel gets it; without one it goes round.
        if (!m_root->tab(k.shift) && !(m_options.leave && m_options.leave())) m_root->tab(k.shift);
        return true;
    }
    if (m_root->key(k) || m_root->command(k)) return true;
    return m_options.shortcut && m_options.shortcut(code);
}

} // namespace segno
