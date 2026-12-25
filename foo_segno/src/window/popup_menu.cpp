#include "window/popup_menu.h"

#include "look/measures.h"
#include "ui/menu_view.h"
#include "ui/root.h"
#include "window/automation.h"
#include "window/screen_clock.h"
#include "window/surface.h"

#include <dwmapi.h>
#include <windowsx.h>

#include <chrono>
#include <cmath>
#include <utility>

extern "C" IMAGE_DOS_HEADER __ImageBase; // this DLL

namespace segno {

using namespace measure;

// ---- Places -----------------------------------------------------------------------------------------------------------

namespace {

struct span {
    LONG from, to;
};
using spans = std::vector<span>;
spans across(const rooms& in, float px) {
    spans all;
    const LONG edge = std::lround(menu_edge * px);
    for (const RECT& r : in) all.push_back({r.left + edge, r.right - edge});
    return all;
}
spans down(const rooms& in, float px) {
    spans all;
    const LONG edge = std::lround(menu_edge * px);
    for (const RECT& r : in) all.push_back({r.top + edge, r.bottom - edge});
    return all;
}

// Moved as little as needed to be in the first room that is large enough.
LONG pushed(LONG wanted, LONG length, const spans& in) {
    for (const auto [from, to] : in)
        if (length <= to - from) return std::clamp(wanted, from, to - length);
    return in.empty() ? wanted : in.back().from;
}
// At one of two places, in the first room where one of them fits.
LONG one_of(LONG wanted, LONG other, LONG length, const spans& in) {
    for (const auto [from, to] : in)
        for (const LONG at : {wanted, other})
            if (at >= from && at + length <= to) return at;
    return pushed(wanted, length, in);
}
RECT box(LONG x, LONG y, SIZE of) { return {x, y, x + of.cx, y + of.cy}; }

} // namespace

RECT place_menu(SIZE of, const RECT& at, opens how, const rooms& in, float px) {
    const LONG away = how == opens::at ? 0 : std::lround(menu_away * px);
    const LONG under = at.bottom + away, over = at.top - away - of.cy, y = how == opens::above ? one_of(over, under, of.cy, down(in, px)) : one_of(under, over, of.cy, down(in, px));
    if (how == opens::at) return box(one_of(at.left, at.right - of.cx, of.cx, across(in, px)), y, of);
    return box(pushed(how == opens::by_left ? at.left : (at.left + at.right - of.cx) / 2, of.cx, across(in, px)), y, of);
}

RECT place_beside(SIZE of, const RECT& entry, const RECT& before, bool& left, const rooms& in, float px) {
    const LONG over = std::lround(menu_overlap * px), at_left = before.left + over - of.cx, at_right = before.right - over;
    const LONG x = one_of(left ? at_left : at_right, left ? at_right : at_left, of.cx, across(in, px));
    left = x < before.left;
    return box(x, pushed(entry.top - std::lround(menu_side * px), of.cy, down(in, px)), of);
}

// ---- The windows ------------------------------------------------------------------------------------------------------

namespace {

HWND root_of(HWND w) { return GetAncestor(w, GA_ROOT); }
RECT whole(HWND w) {
    RECT r{};
    GetWindowRect(w, &r);
    return r;
}

constexpr UINT msg_step = WM_APP + 1; // to the first menu's window

class open_menu {
public:
    open_menu(HWND owner, const RECT& at, opens how, const menu& m, const paints& colours, bool by_keys);
    ~open_menu();
    open_menu(const open_menu&) = delete;
    open_menu& operator=(const open_menu&) = delete;

    std::function<void()> run();
    void front(HWND now);
    static inline open_menu* there = nullptr; // one at a time

private:
    // One menu of those that are open, each at the side of the one before.
    struct level final : root {
        level(open_menu& all, const menu& m, bool at_side, const std::wstring& name);
        ~level();
        void show(const RECT& at);
        void paint();
        void go(int stop) { set_focus(&view, stop); }
        point inside(POINT screen) const;
        RECT place() const;

        void resize(float w, float h) override { view.place({0, 0, w, h}); }
        float step(passed t) override { return view.step(t); }
        void draw() override;
        const paints& colours() const override { return all.m_colours; }
        void windows_colours_changed() override {}
        std::vector<part*> parts() override { return {&view}; }

        open_menu& all;
        menu_view view;
        HWND window;
        surface shown{window};
        automation told;
        int open = -1;     // the entry whose menu is the next level
        bool left = false; // it stands left of the one before
        bool round = false;
    };
    static LRESULT CALLBACK procedure(HWND w, UINT m, WPARAM wp, LPARAM lp);

    void end();
    bool stands() const; // the panel can be seen, where it was when the menu opened
    bool take(const MSG& m); // true: it was for the menu
    bool mouse(const MSG& m);
    void moved(POINT at);
    void pressed(POINT at);
    void released(POINT at);
    bool key(WPARAM code); // true: used
    void letter(wchar_t c);
    void rest_over(); // the time after which the menu of the entry with the mouse opens, or another one closes

    level& active() { return *m_levels[m_active]; }
    int level_at(POINT screen) const;
    void go(int stop);                                   // in the one that is active
    void activate(size_t n);
    void use(level& in, int stop, bool by_keys);
    void open(size_t in, int stop, bool by_keys);
    void close_from(size_t n);
    void changed();
    void step(float seconds); // the highlight goes on
    void refreshed();
    SIZE size_of(const menu_view& v) const;

    const HWND m_owner;
    const paints m_colours;
    const float m_px;
    painter m_painter;
    rooms m_rooms; // the panel, and its screen; no screen: it stands beside all of them
    std::vector<std::unique_ptr<level>> m_levels;
    size_t m_active = 0; // which one has the keyboard
    POINT m_mouse{};
    level* m_bar = nullptr; // whose scroll bar the mouse holds
    bool m_down = false, m_over = false;
    UINT_PTR m_timer = 0;
    std::optional<screen_clock> m_clock; // runs only while a highlight moves
    std::chrono::steady_clock::time_point m_last; // when it moved last
    bool m_still = false;                // Windows' animations are off
    HWINEVENTHOOK m_front = nullptr, m_moves = nullptr;
    bool m_in_front = GetForegroundWindow() == root_of(m_owner);
    const RECT m_stood = whole(m_owner);
    std::function<void()> m_chosen;
};

open_menu::level::level(open_menu& all, const menu& m, bool at_side, const std::wstring& name)
    : root(all.m_painter), all(all), view(all.m_painter, m, at_side, L"", [this](int stop) { this->all.use(*this, stop, true); }),
      window([&] {
          const WNDCLASSW c{.style = CS_DROPSHADOW, .lpfnWndProc = procedure, .hInstance = reinterpret_cast<HINSTANCE>(&__ImageBase),
              .hCursor = LoadCursorW(nullptr, IDC_ARROW), .lpszClassName = L"foo_segno_menu"};
          RegisterClassW(&c);
          return CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, c.lpszClassName, name.c_str(), WS_POPUP, 0, 0, 0, 0, all.m_owner, nullptr, c.hInstance, nullptr);
      }()),
      told(window, *this, [this](const std::function<void()>& what) {
          const auto us = std::ranges::find(this->all.m_levels, this, &std::unique_ptr<level>::get);
          this->all.activate(static_cast<size_t>(us - this->all.m_levels.begin()));
          what();
          this->all.changed();
      }, automation::kind::menu, name) {
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    // Windows 11 rounds it and gives it its line, so that its shadow has the same shape. Before that it has corners.
    constexpr DWM_WINDOW_CORNER_PREFERENCE corners = DWMWCP_ROUND;
    round = SUCCEEDED(DwmSetWindowAttribute(window, DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof corners));
    const COLORREF line = line_of(all.m_colours);
    if (round) DwmSetWindowAttribute(window, DWMWA_BORDER_COLOR, &line, sizeof line);
}

open_menu::level::~level() {
    all.m_painter.use(nullptr);
    if (!window) return;
    SetWindowLongPtrW(window, GWLP_USERDATA, 0);
    DestroyWindow(window);
}

void open_menu::level::show(const RECT& at) {
    SetWindowPos(window, HWND_TOP, at.left, at.top, at.right - at.left, at.bottom - at.top, SWP_NOACTIVATE);
    paint(); // first, so that it does not come empty
    ShowWindow(window, SW_SHOWNOACTIVATE);
    told.opened();
}

void open_menu::level::paint() {
    for (int i = 0; i < 2; ++i) { // the second time on a new device, when the last one was lost
        auto* const dc = shown.begin();
        all.m_painter.use(dc);
        if (!dc) return;
        resize(shown.size().width, shown.size().height);
        draw();
        if (shown.end()) return;
        all.m_painter.use(nullptr);
    }
}

void open_menu::level::draw() {
    const paints& c = colours();
    m_painter.box(view.area(), 0, c.over);
    m_painter.stand_on(c.over);
    view.draw(m_painter, c);
    if (!round) m_painter.edge(view.area(), 0, 1, c.over_edge);
}

RECT open_menu::level::place() const { return whole(window); }
point open_menu::level::inside(POINT screen) const {
    const RECT r = place();
    return {static_cast<float>(screen.x - r.left) / all.m_px, static_cast<float>(screen.y - r.top) / all.m_px};
}

LRESULT CALLBACK open_menu::procedure(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    auto* const l = reinterpret_cast<level*>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (!l) return DefWindowProcW(w, m, wp, lp);
    switch (m) {
    case WM_GETOBJECT:
        if (const auto r = l->told.asked(wp, lp)) return *r;
        break;
    case msg_step:
        l->all.refreshed();
        return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT:
        ValidateRect(w, nullptr);
        l->paint();
        return 0;
    case WM_CAPTURECHANGED: // somebody else wants the mouse
        l->all.end();
        return 0;
    case WM_DESTROY: // with its owner
        l->window = nullptr;
        l->all.end();
        return 0;
    default: break;
    }
    return DefWindowProcW(w, m, wp, lp);
}

// ---- Opening and closing ----------------------------------------------------------------------------------------------

open_menu::open_menu(HWND owner, const RECT& at, opens how, const menu& m, const paints& colours, bool by_keys)
    : m_owner(owner), m_colours(on_over(colours)), m_px(static_cast<float>(GetDpiForWindow(owner)) / 96) {
    there = this;
    RECT panel{};
    GetClientRect(owner, &panel);
    MapWindowPoints(owner, nullptr, reinterpret_cast<POINT*>(&panel), 2);
    HMONITOR screen = MonitorFromPoint({at.left, at.top}, MONITOR_DEFAULTTONULL);
    if (!screen) screen = MonitorFromWindow(owner, MONITOR_DEFAULTTONULL);
    MONITORINFO i{.cbSize = sizeof i};
    if (screen && GetMonitorInfoW(screen, &i)) {
        if (IntersectRect(&panel, &panel, &i.rcWork)) m_rooms.push_back(panel);
        m_rooms.push_back(i.rcWork);
    } else m_rooms.push_back(panel);

    GetCursorPos(&m_mouse); // where it rests it chooses nothing
    m_levels.push_back(std::make_unique<level>(*this, m, false, L"Menu"));
    BOOL moves = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0);
    m_still = !moves;
    m_clock.emplace(active().window, msg_step);
    active().show(place_menu(size_of(active().view), at, how, m_rooms, m_px));
    if (by_keys) go(active().view.first());
    SetCapture(active().window); // so that a press elsewhere comes here
    SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    // The owner, a window inside of another, is not told when that one goes behind others, moves, is minimised or hidden.
    constexpr DWORD later = WINEVENT_OUTOFCONTEXT;
    m_front = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, [](HWINEVENTHOOK, DWORD, HWND w, LONG, LONG, DWORD, DWORD) { front_changed(w); }, 0, 0, later);
    m_moves = SetWinEventHook(EVENT_OBJECT_HIDE, EVENT_OBJECT_LOCATIONCHANGE, nullptr, [](HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) {
        if (there && !there->stands()) there->end();
    }, GetCurrentProcessId(), GetCurrentThreadId(), later);
    changed();
}

open_menu::~open_menu() {
    m_over = true;
    m_clock.reset();
    for (const HWINEVENTHOOK h : {m_front, m_moves})
        if (h) UnhookWinEvent(h);
    if (m_timer) KillTimer(nullptr, m_timer);
    if (!m_levels.empty() && GetCapture() == m_levels.front()->window) ReleaseCapture();
    while (!m_levels.empty()) m_levels.pop_back();
    there = nullptr;
}

bool open_menu::stands() const {
    const RECT now = whole(m_owner);
    return IsWindowVisible(m_owner) && EqualRect(&now, &m_stood);
}

void open_menu::front(HWND now) {
    const bool ours = root_of(now) == root_of(m_owner);
    if (std::exchange(m_in_front, ours) && !ours) end();
}

void open_menu::end() {
    m_over = true;
    PostThreadMessageW(GetCurrentThreadId(), WM_NULL, 0, 0); // the loop may be waiting
}

SIZE open_menu::size_of(const menu_view& v) const {
    const LONG most_wide = m_rooms.back().right - m_rooms.back().left, most_high = m_rooms.back().bottom - m_rooms.back().top, edge = std::lround(2 * menu_edge * m_px);
    return {std::min(std::lround(v.size().width * m_px), most_wide - edge), std::min(std::lround(v.size().height * m_px), most_high - edge)};
}

void open_menu::open(size_t in, int stop, bool by_keys) {
    close_from(in + 1);
    level& before = *m_levels[in];
    const menu_item& entry = before.view.entry(stop);
    before.open = stop;
    before.view.open(stop);
    m_levels.push_back(std::make_unique<level>(*this, entry.more, true, entry.words));
    level& next = *m_levels.back();
    const RECT all = before.place(); // of the entry only the height counts
    const rect r = before.view.place_of(stop);
    const RECT row{all.left, all.top + std::lround(r.top * m_px), all.right, all.top + std::lround(r.bottom * m_px)};
    next.left = before.left;
    next.show(place_beside(size_of(next.view), row, all, next.left, m_rooms, m_px));
    if (by_keys) activate(in + 1), next.go(next.view.first());
}

void open_menu::close_from(size_t n) {
    if (n >= m_levels.size()) return;
    m_bar = nullptr;
    while (m_levels.size() > n) m_levels.pop_back();
    m_levels.back()->open = -1;
    m_levels.back()->view.open(-1);
    m_active = std::min(m_active, n - 1);
}

void open_menu::activate(size_t n) { m_active = n; }
void open_menu::go(int stop) { active().go(stop); }

void open_menu::use(level& in, int stop, bool by_keys) {
    const menu_item& entry = in.view.entry(stop);
    const auto n = static_cast<size_t>(std::ranges::find(m_levels, &in, &std::unique_ptr<level>::get) - m_levels.begin());
    if (entry.run) m_chosen = entry.run, end();
    else if (entry.more.empty()) return;
    else if (in.open != stop) open(n, stop, by_keys);
    else if (by_keys) close_from(n + 1);
}

// Whatever may be different now is painted and told.
void open_menu::changed() {
    for (size_t i = 0; i < m_levels.size(); ++i) {
        level& l = *m_levels[i];
        l.keyboard(i == m_active);
        InvalidateRect(l.window, nullptr, FALSE);
        l.told.follow(true);
    }
    if (m_clock->running()) return;
    m_last = std::chrono::steady_clock::now();
    step(0);
}

void open_menu::step(float seconds) {
    bool moves = false;
    for (const auto& l : m_levels)
        if (l->step({seconds, m_still}) == 0) moves = true, InvalidateRect(l->window, nullptr, FALSE);
    m_clock->run(moves);
}

void open_menu::refreshed() {
    m_clock->taken();
    const auto now = std::chrono::steady_clock::now();
    step(std::chrono::duration<float>(now - std::exchange(m_last, now)).count());
}

// ---- Mouse and keyboard -----------------------------------------------------------------------------------------------

std::function<void()> open_menu::run() {
    for (MSG m; !m_over && IsWindow(m_owner);) {
        const BOOL got = GetMessageW(&m, nullptr, 0, 0);
        if (got <= 0) { // the program ends
            if (!got) PostQuitMessage(static_cast<int>(m.wParam));
            break;
        }
        if (!take(m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    return std::exchange(m_chosen, {});
}

bool open_menu::take(const MSG& m) {
    if (m.message >= WM_MOUSEFIRST && m.message <= WM_MOUSELAST) return mouse(m);
    switch (m.message) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (!key(m.wParam)) return TranslateMessage(&m), true; // its letter comes by itself
        break;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (m.wParam != VK_APPS) return true;
        end(); // not when it goes down: its way up would open the next menu
        break;
    case WM_CHAR: letter(static_cast<wchar_t>(m.wParam)); break;
    case WM_SYSCHAR:
    case WM_DEADCHAR: return true;
    case WM_TIMER:
        if (m.hwnd || m.wParam != m_timer) return false;
        rest_over();
        break;
    default: return false;
    }
    if (!m_over) changed();
    return true;
}

bool open_menu::mouse(const MSG& m) {
    POINT at{GET_X_LPARAM(m.lParam), GET_Y_LPARAM(m.lParam)};
    if (m.message != WM_MOUSEWHEEL && m.message != WM_MOUSEHWHEEL) ClientToScreen(m.hwnd, &at);
    switch (m.message) {
    case WM_MOUSEMOVE:
        if (at.x == m_mouse.x && at.y == m_mouse.y) return true; // Windows says it again when a window has come
        if (const auto was = std::pair(m_active, active().view.focused()); moved(at), !m_bar && was == std::pair(m_active, active().view.focused())) return true;
        break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK: pressed(at); break;
    case WM_LBUTTONUP:
    case WM_RBUTTONUP: released(at); break;
    case WM_MOUSEWHEEL:
        if (const int n = level_at(at); n >= 0) {
            m_levels[static_cast<size_t>(n)]->view.turn(static_cast<float>(GET_WHEEL_DELTA_WPARAM(m.wParam)) / WHEEL_DELTA);
            moved(at);
        }
        break;
    default: return true;
    }
    if (!m_over) changed();
    return true;
}

int open_menu::level_at(POINT screen) const {
    for (size_t i = m_levels.size(); i-- > 0;)
        if (const RECT r = m_levels[i]->place(); PtInRect(&r, screen)) return static_cast<int>(i);
    return -1;
}

void open_menu::moved(POINT at) {
    m_mouse = at;
    if (m_bar) return m_bar->view.scroll().drag(m_bar->inside(at));
    const int n = level_at(at);
    if (n >= 0 && static_cast<size_t>(n) != m_active) {
        go(active().open);
        activate(static_cast<size_t>(n));
        for (size_t i = 0; i < m_active; ++i) m_levels[i]->go(m_levels[i]->open); // they led here
    }
    level& in = active();
    const int stop = n < 0 ? -1 : in.view.stop_at(in.inside(at));
    if (stop >= 0 && stop == in.view.focused()) return;
    go(stop < 0 ? in.open : stop);
    if (m_timer) KillTimer(nullptr, std::exchange(m_timer, 0));
    if (stop < 0 || stop == in.open || (in.open < 0 && in.view.entry(stop).more.empty())) return;
    DWORD rest = 400;
    SystemParametersInfoW(SPI_GETMENUSHOWDELAY, 0, &rest, 0);
    m_timer = SetTimer(nullptr, 0, rest, nullptr);
}

void open_menu::rest_over() {
    KillTimer(nullptr, std::exchange(m_timer, 0));
    const int stop = active().view.focused();
    if (stop == active().open) return;
    if (stop >= 0 && !active().view.entry(stop).more.empty()) open(m_active, stop, false);
    else close_from(m_active + 1);
}

void open_menu::pressed(POINT at) {
    const int n = level_at(at);
    if (n < 0) return end();
    moved(at);
    level& in = *m_levels[static_cast<size_t>(n)];
    const point here = in.inside(at);
    m_down = true;
    if (in.view.scroll().on_bar(here)) in.view.scroll().grab(here), m_bar = &in;
    else if (const int stop = in.view.stop_at(here); stop >= 0 && !in.view.entry(stop).more.empty()) use(in, stop, false);
}

// Also one that was pressed on another entry, as in Windows' menus.
void open_menu::released(POINT at) {
    if (!std::exchange(m_down, false) || std::exchange(m_bar, nullptr)) return;
    const int n = level_at(at);
    if (n < 0) return;
    level& in = *m_levels[static_cast<size_t>(n)];
    if (const int stop = in.view.stop_at(in.inside(at)); stop >= 0 && in.view.entry(stop).run) use(in, stop, false);
}

bool open_menu::key(WPARAM code) {
    const menu_view& in = active().view;
    const int now = in.focused();
    const auto to = [&](int stop) { close_from(m_active + 1), go(stop); };
    if (m_timer) KillTimer(nullptr, std::exchange(m_timer, 0));
    switch (code) {
    case VK_DOWN: to(in.next(now, 1)); break;
    case VK_UP: to(in.next(now, -1)); break;
    case VK_HOME: to(in.next(-1, 1)); break;
    case VK_END: to(in.next(0, -1)); break;
    case VK_RIGHT:
        if (now >= 0 && !in.entry(now).more.empty()) open(m_active, now, true);
        break;
    case VK_LEFT:
        if (m_active > 0) close_from(m_active);
        break;
    case VK_ESCAPE:
        if (m_active > 0) close_from(m_active);
        else end();
        break;
    case VK_RETURN:
    case VK_SPACE:
        if (now < 0) break;
        if (in.entry(now).more.empty()) use(active(), now, true);
        else open(m_active, now, true);
        break;
    case VK_MENU:
    case VK_F10: end(); break;
    case VK_APPS: break;
    default: return false;
    }
    return true;
}
void open_menu::letter(wchar_t c) {
    if (c <= L' ') return;
    const auto [stop, only] = active().view.with_letter(c);
    if (stop < 0) return;
    close_from(m_active + 1);
    go(stop);
    if (only) use(active(), stop, true);
}

} // namespace

std::function<void()> show_menu(HWND owner, const RECT& at, opens how, const menu& m, const paints& colours, bool by_keys) {
    if (m.empty() || open_menu::there) return {};
    SendMessageW(owner, WM_ENTERMENULOOP, TRUE, 0);
    auto chosen = open_menu(owner, at, how, m, colours, by_keys).run();
    if (IsWindow(owner)) SendMessageW(owner, WM_EXITMENULOOP, TRUE, 0);
    else chosen = {};
    return chosen;
}

void front_changed(HWND now) {
    if (open_menu::there) open_menu::there->front(now);
}

} // namespace segno
