#include "choose.h"
#include "frame_window.h"
#include "segno/text.h"
#include "ui/menu_view.h"
#include "ui/menus.h"
#include "window/popup_menu.h"

#include <windowsx.h>

using namespace segno;

namespace {

bool is(const RECT& r, LONG left, LONG top) { return r.left == left && r.top == top; }

// A menu in real windows, beside every screen, where the panel is the only room. The steps go on while it is open, each once the
// messages of the one before have been used.
struct stage {
    HWND owner, teller;
    std::vector<std::function<bool()>> steps; // false: not yet, again
    size_t at = 0;
    std::string chosen;
    int entered = 0, left = 0, presses = 0;
    WPARAM quit = 0;
    paints colours = neutral_paints(false);
    painter measure;
    menu m{does(L"Play"), does(L"Shuffle"), {}, {.words = L"Rating", .more = {does(L"★"), does(L"★★"), does(L"★★★")}}, {.words = L"Off"}, does(L"Show album")};

    explicit stage(int high = 600) {
        const WNDCLASSW c{.lpfnWndProc = procedure, .lpszClassName = L"foo_segno_menu_test"};
        RegisterClassW(&c);
        owner = CreateWindowExW(WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP | WS_VISIBLE, -30000, -30000, 1200, high, nullptr, nullptr, nullptr, nullptr);
        teller = CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr);
        for (const HWND w : {owner, teller}) SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    }
    ~stage() {
        DestroyWindow(teller);
        if (IsWindow(owner)) DestroyWindow(owner);
    }
    static LRESULT CALLBACK procedure(HWND w, UINT m, WPARAM wp, LPARAM lp) {
        if (auto* const s = reinterpret_cast<stage*>(GetWindowLongPtrW(w, GWLP_USERDATA))) {
            s->entered += m == WM_ENTERMENULOOP, s->left += m == WM_EXITMENULOOP, s->presses += m == WM_LBUTTONDOWN;
            if (w == s->teller && m == WM_APP && s->at < s->steps.size()) {
                if (s->steps[s->at]()) ++s->at, PostMessageW(w, WM_APP, 0, 0);
                else SetTimer(w, 2, 10, nullptr); // timers come only once no messages wait
            }
            if (w == s->teller && m == WM_TIMER && wp == 2) KillTimer(w, 2), PostMessageW(w, WM_APP, 0, 0);
            if (w == s->teller && m == WM_TIMER && wp == 1) {
                CHECK(!"closed in time");
                PostMessageW(s->owner, WM_SYSKEYDOWN, VK_F10, 0);
            }
        }
        return DefWindowProcW(w, m, wp, lp);
    }
    menu_item does(const wchar_t* words) {
        return {.words = words, .run = [this, words] { chosen = segno::utf8(words); }};
    }

    stage& then(std::function<void()> f) { return steps.push_back([f = std::move(f)] { f(); return true; }), *this; }
    stage& until(std::function<bool()> f) { return steps.push_back(std::move(f)), *this; }
    stage& key(WPARAM code) { return then([this, code] { PostMessageW(owner, WM_KEYDOWN, code, 0); }); }
    stage& letter(wchar_t c) { return then([this, c] { PostMessageW(owner, WM_CHAR, c, 0); }); }
    // The mouse on an entry of the menu with this name.
    stage& mouse(UINT what, const wchar_t* in, int stop) { return then([this, what, in, stop] { send(what, place(in, stop)); }); }
    stage& click(const wchar_t* in, int stop) { return mouse(WM_MOUSEMOVE, in, stop).mouse(WM_LBUTTONDOWN, in, stop).mouse(WM_LBUTTONUP, in, stop); }
    stage& has(std::vector<std::wstring> names) { return then([this, names = std::move(names)] { CHECK(open() == names); }); }

    void send(UINT what, POINT screen) {
        ScreenToClient(owner, &screen);
        PostMessageW(owner, what, 0, MAKELPARAM(screen.x, screen.y));
    }
    POINT place(const wchar_t* in, int stop) const {
        const menu& of = std::wstring_view(in) == L"Menu" ? m : std::ranges::find(m, in, &menu_item::words)->more;
        menu_view v(measure, of, true, L"", [](int) {});
        v.place({0, 0, v.size().width, v.size().height});
        const float px = static_cast<float>(GetDpiForWindow(owner)) / 96;
        const RECT r = rect_of(in);
        return {r.left + 40, r.top + std::lround(centre(v.place_of(stop)).y * px)};
    }
    // The menus' windows, of this program only: its tests can run twice at the same time.
    static std::vector<std::pair<std::wstring, HWND>> windows() {
        std::vector<std::pair<std::wstring, HWND>> all;
        EnumThreadWindows(GetCurrentThreadId(), [](HWND w, LPARAM lp) {
            wchar_t kind[40]{}, name[40]{};
            GetClassNameW(w, kind, 40), GetWindowTextW(w, name, 40);
            if (std::wstring_view(kind) == L"foo_segno_menu" && IsWindowVisible(w)) reinterpret_cast<decltype(all)*>(lp)->push_back({name, w});
            return TRUE;
        }, reinterpret_cast<LPARAM>(&all));
        return all;
    }
    static RECT rect_of(const std::wstring& name) {
        RECT r{};
        for (const auto& [is, w] : windows())
            if (is == name) GetWindowRect(w, &r);
        return r;
    }
    static std::vector<std::wstring> open() { // in the order of their names
        std::vector<std::wstring> names;
        for (const auto& [name, w] : windows()) names.push_back(name);
        std::ranges::sort(names);
        return names;
    }
    // Shows it, does all the steps, and says what was chosen.
    std::string run(bool by_keys = false, POINT client = {20, 20}) {
        at = 0, chosen.clear();
        PostMessageW(teller, WM_APP, 0, 0);
        SetTimer(teller, 1, 5000, nullptr);
        ClientToScreen(owner, &client);
        const auto f = show_menu(owner, {client.x, client.y, client.x, client.y}, opens::at, m, colours, by_keys);
        KillTimer(teller, 1);
        CHECK(at + 1 >= steps.size() && open().empty()); // the last one closes it
        steps.clear();
        for (MSG rest; PeekMessageW(&rest, nullptr, 0, 0, PM_REMOVE); DispatchMessageW(&rest))
            if (rest.message == WM_QUIT) quit = rest.wParam;
        if (f) f();
        return chosen;
    }
};
using names = std::vector<std::wstring>;

} // namespace

TEST(menu_place, "FB-UI-05: a menu opens at the pointer or 8 clear of its button, and stays in the panel, or on the screen where that is too small") {
    const rooms in{{0, 0, 1000, 800}, {-500, -200, 1500, 1000}};
    const auto at = [&](LONG x, LONG y, SIZE of) { return place_menu(of, {x, y, x, y}, opens::at, in, 1); };
    CHECK(is(at(100, 100, {200, 300}), 100, 100) && is(at(950, 700, {200, 300}), 750, 400));
    CHECK(is(at(100, 100, {200, 780}), 100, 100)); // out of the panel rather than over the pointer
    CHECK(is(at(100, 100, {200, 900}), 100, 92)); // higher than the panel
    const RECT button{900, 50, 940, 90};
    CHECK(is(place_menu({100, 300}, button, opens::by_left, in, 1), 892, 98) && is(place_menu({100, 300}, button, opens::by_middle, in, 1), 870, 98));
    CHECK(is(place_menu({300, 300}, button, opens::by_middle, in, 1), 692, 98));
    CHECK(is(place_menu({100, 300}, {100, 700, 140, 740}, opens::by_left, in, 1), 100, 392)); // above
    CHECK(is(place_menu({100, 300}, {100, 400, 140, 440}, opens::above, in, 1), 70, 92) && is(place_menu({100, 300}, {100, 400, 140, 440}, opens::by_middle, in, 1), 70, 448));
    CHECK(is(place_menu({200, 300}, {200, 100, 280, 180}, opens::by_left, {{0, 0, 2000, 1600}}, 2), 200, 196));
}

TEST(menu_beside, "FB-UI-05: a menu at an entry's side changes sides where there is no room, and the next one goes on that way") {
    const rooms in{{0, 0, 1000, 800}};
    bool left = false;
    CHECK(is(place_beside({200, 300}, {100, 200, 300, 232}, {100, 100, 300, 400}, left, in, 1), 296, 194) && !left);
    CHECK(is(place_beside({200, 300}, {700, 700, 900, 732}, {700, 500, 900, 790}, left, in, 1), 504, 492) && left);
    CHECK(is(place_beside({200, 300}, {504, 500, 704, 532}, {504, 492, 704, 792}, left, in, 1), 308, 492) && left);
    CHECK(is(place_beside({200, 300}, {100, 200, 300, 232}, {100, 100, 300, 400}, left, in, 1), 296, 194) && !left);
}

TEST(menu_keys, "FB-UI-05: the arrows, Home and End go round all entries, also what is off, Right and Left into a menu and out, and Enter chooses") {
    stage s;
    CHECK(s.key(VK_DOWN).key(VK_DOWN).key(VK_RETURN).run() == "Shuffle");
    CHECK(s.key(VK_RETURN).run(true) == "Play"); // opened with the keyboard: it begins there
    CHECK(s.key(VK_UP).key(VK_SPACE).run(true) == "Show album");
    CHECK(s.key(VK_END).key(VK_HOME).key(VK_RETURN).run() == "Play");
    CHECK(s.letter(L'r').key(VK_LEFT).has({L"Menu"}).key(VK_RIGHT).has({L"Menu", L"Rating"}).key(VK_DOWN).key(VK_RETURN).run() == "★★");
    // Enter does nothing on the one that is off, and the next key goes on from there.
    CHECK(s.key(VK_END).key(VK_UP).key(VK_RETURN).key(VK_SPACE).key(VK_RIGHT).has({L"Menu"}).key(VK_UP).key(VK_RETURN).has({L"Menu", L"Rating"}).key(VK_RETURN).run() == "★");
    CHECK(s.letter(L'r').key(VK_LEFT).has({L"Menu"}).key(VK_DOWN).key(VK_DOWN).key(VK_RETURN).run() == "Show album");
}

TEST(menu_letters, "FB-UI-05: a first letter chooses at once when only one begins with it, and goes from one to the next otherwise") {
    stage s;
    CHECK(s.letter(L'p').run() == "Play");
    CHECK(s.letter(L'S').letter(L's').key(VK_RETURN).run() == "Show album");
    CHECK(s.letter(L'o').letter(L'x').letter(L'r').has({L"Menu", L"Rating"}).key(VK_RETURN).run() == "★");
}

TEST(menu_closes, "FB-UI-05: Esc closes one menu, F10 and the menu key all, and so do another window in front and the end of the panel") {
    stage s;
    CHECK(s.letter(L'r').key(VK_ESCAPE).has({L"Menu"}).key(VK_ESCAPE).run().empty());
    CHECK(s.letter(L'r').then([&] { PostMessageW(s.owner, WM_SYSKEYDOWN, VK_F10, 0); }).run().empty());
    CHECK(s.key(VK_APPS).has({L"Menu"}).then([&] { PostMessageW(s.owner, WM_KEYUP, VK_APPS, 0); }).run().empty());
    const auto front = [](HWND w) { return [w] { front_changed(w); }; };
    CHECK(s.then(front(s.owner)).has({L"Menu"}).then(front(GetDesktopWindow())).run().empty());
    CHECK(s.entered == 4 && s.left == 4);
    CHECK(s.then([&] { CHECK(!show_menu(s.owner, {}, opens::at, s.m, s.colours, false)); }).key(VK_ESCAPE).run().empty()); // one at a time
    CHECK(s.then([&] { PostQuitMessage(7); }).run().empty());
    CHECK(s.quit == 7);
    CHECK(s.key(VK_DOWN).then([&] { DestroyWindow(s.owner); }).run().empty());
}

TEST(menu_left_behind, "FB-UI-05: a menu closes when its panel moves, changes its size or is hidden, by itself or with the window around it") {
    stage s;
    const auto place = [&](LONG x, LONG wide) { return [&s, x, wide] { SetWindowPos(s.owner, nullptr, x, -30000, wide, 600, SWP_NOZORDER | SWP_NOACTIVATE); }; };
    CHECK(s.then(place(-29990, 1200)).run().empty());
    CHECK(s.then(place(-29990, 1100)).run().empty());
    CHECK(s.then(place(-29990, 1100)).has({L"Menu"}).key(VK_ESCAPE).run().empty()); // the same place
    const HWND around = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP | WS_VISIBLE, -30000, -30000, 1300, 700, nullptr, nullptr, nullptr, nullptr);
    SetWindowLongPtrW(s.owner, GWL_STYLE, WS_CHILD | WS_VISIBLE);
    SetParent(s.owner, around);
    CHECK(s.then([&] { SetWindowPos(around, nullptr, -29900, -30000, 1300, 700, SWP_NOZORDER | SWP_NOACTIVATE); }).run().empty());
    CHECK(s.then([&] { ShowWindow(around, SW_HIDE); }).run().empty());
    DestroyWindow(around);
}

TEST(menu_mouse, "FB-UI-05: a click chooses, one on a line or on what is off does nothing, and one elsewhere only closes the menu") {
    stage s;
    CHECK(s.click(L"Menu", 1).run() == "Shuffle");
    CHECK(s.click(L"Menu", 3).has({L"Menu"}).then([&] { s.send(WM_LBUTTONDOWN, {-29000, -29500}); }).run().empty() && s.presses == 0);
    CHECK(s.click(L"Menu", 2).has({L"Menu", L"Rating"}).click(L"Rating", 2).run() == "★★★");
    // The rest of the mouse opens it too, and on another entry closes it.
    CHECK(s.mouse(WM_MOUSEMOVE, L"Menu", 2).until([] { return stage::open() == names{L"Menu", L"Rating"}; }).mouse(WM_MOUSEMOVE, L"Menu", 0)
              .until([] { return stage::open() == names{L"Menu"}; }).key(VK_RETURN).run() == "Play");
}

TEST(menu_sides, "FB-UI-05: a menu at the edge of its room opens to the left of the pointer, and so does the one at its side") {
    stage s;
    RECT first{}, second{};
    s.letter(L'r').then([&] { first = stage::rect_of(L"Menu"), second = stage::rect_of(L"Rating"); }).key(VK_ESCAPE).key(VK_ESCAPE).run(false, {1190, 20});
    CHECK(first.right == -30000 + 1190 && second.left < first.left && second.right > first.left && second.right < first.left + 20);
}

TEST(menu_too_long, "FB-UI-05: a menu higher than the screen scrolls to what the keyboard is on") {
    stage s(300);
    static const std::vector<std::wstring> all = [] {
        std::vector<std::wstring> made;
        for (int i = 0; i < 40; ++i) made.push_back(L"Entry " + std::to_wstring(i));
        return made;
    }();
    s.m.clear();
    for (const auto& one : all) s.m.push_back(s.does(one.c_str()));
    RECT r{};
    CHECK(s.then([&] { r = stage::rect_of(L"Menu"); }).key(VK_END).key(VK_RETURN).run() == "Entry 39");
    const LONG edge = std::lround(measure::menu_edge * static_cast<float>(GetDpiForWindow(s.owner)) / 96);
    CHECK(r.top == -30000 + edge && r.bottom == -30000 + 300 - edge);

    menu_view v(s.measure, s.m, false, L"", [](int) {});
    v.place({0, 0, v.size().width, 200});
    CHECK(v.place_of(39).top > 200);
    v.focus(39);
    CHECK(near_to(v.place_of(39).bottom, 200 - measure::menu_side) && v.stop_at({30, 10}) > 30);
    v.focus(0);
    CHECK(near_to(v.place_of(0).top, measure::menu_side));
    v.turn(-1);
    CHECK(near_to(v.place_of(0).top, measure::menu_side - 3 * measure::menu_row));
}

TEST(menu_said, "FB-UI-06: a screen reader hears an entry's words, keys and place, whether it is on, checked or open, and stars as a number") {
    painter p;
    const menu m{{.words = L"Remove", .run = [] {}, .keys = L"Del"}, {}, {.words = L"★★", .run = [] {}, .checked = true}, {.words = L"★"},
        {.words = L"More", .more = {{.words = L"One"}}}, {.words = L"Sign out", .run = [] {}, .about = L"Ann"}};
    menu_view v(p, m, false, L"", [](int) {});
    v.place({0, 0, v.size().width, v.size().height});
    const auto first = v.told(0), stars = v.told(1), off = v.told(2);
    CHECK(first.is == spoken::role::item && first.name == L"Remove" && first.keys == L"Del" && first.on && !first.chosen && first.place == 1 && first.of == 5);
    CHECK(stars.name == L"2 stars" && stars.chosen == true && off.name == L"1 star" && !off.on);
    CHECK(v.told(3).is == spoken::role::submenu && v.told(3).chosen == false && v.told(4).name == L"Sign out, Ann");
    v.open(3);
    CHECK(v.told(3).chosen == true);
}

TEST(menu_main, "FB-UI-05: the button with three lines opens Segno's own entries and foobar2000's whole menu, and Sign out while somebody is signed in") {
    bench b;
    const menu m = main_menu(b.f.tools());
    CHECK(words_of(m) == L"Open file…, Preferences…, -, Sign out, -, foobar2000");
    CHECK(m[0].keys == L"Ctrl+O" && m[1].keys == L"Ctrl+P" && m[3].about == L"Ann" && words_of(m[5].more) == L"File, Edit, Playback" && !m[5].picture.empty());
    choose(m, L"Open file…"), choose(m, L"Sign out"), choose(m[5].more[2].more, L"Stop");
    CHECK(b.segno.count("open") == 1 && b.segno.count("ask to sign out") == 1 && b.segno.done.back() == "stop");
    b.segno.sign_out();
    CHECK(words_of(main_menu(b.f.tools())) == L"Open file…, Preferences…, -, foobar2000");
}

TEST(menu_signs, "FB-UI-05: every entry that does something has a sign, but for the stars") {
    queue_bench b;
    for (const menu& m : {b.at(b.heading()), b.at(b.row(2)), album_menu(b.f.tools(), b.segno.all[0]), artist_menu(b.f.tools(), artist{"r-1", L"Ann"}), playlist_menu(b.f.tools(), b.segno.lists[0])})
        for (const menu_item& i : m) CHECK(i.words.empty() || i.sign);
}
