#include "bench.h"
#include "look/measures.h"
#include "sheet.h"
#include "ui/search_page.h"
#include "window/panel_window.h"

using namespace segno;

namespace {

// A search page alone (FB-UI-09).
struct page_alone {
    bench b;
    search_page page;
    explicit page_alone(const wchar_t* words, int albums = 27) : b({}, true, 1400, 900, albums), page(b.f.tools(), words) {
        page.place({0, 48, 1400, 836});
        settle();
        b.segno.done.clear();
    }
    void settle() {
        for (int i = 0; i < 2; ++i) b.settle(), page.step(at_once);
        b.settle();
    }
    void tab(int n) { page.focus(n), page.key({VK_RETURN}), settle(); }
};

} // namespace

TEST(search_late, "What comes for words that are not in the box any more is not shown") {
    page_alone s(L"red");
    s.page.ask(L"tess");
    s.b.pass(0.01f);
    s.page.ask(L"xyzzy");
    s.page.open_best(); // once its answer is there
    s.b.segno.done.clear();
    s.b.pass(0.015f), s.page.step(at_once), s.b.pass(0); // only that for the words before
    s.settle();
    CHECK(s.b.segno.done.empty() && s.page.stops() == 0);
}

TEST(search_kinds, "Design guide §6: all kinds below each other with two rows of tiles and 20 songs, and Show all leads to the rest of one") {
    page_alone s(L"e", 100);
    // The tabs, three headings with Show all, three lists.
    CHECK(s.page.stops() == 4 + 3 + 3);
    s.page.focus(4 + 4); // Show all of the songs
    s.page.key({VK_RETURN});
    CHECK(s.page.stops() == 4 + 1);
    s.settle();
    CHECK(s.b.segno.count("more 2 20") == 1);
    s.page.focus(4);
    s.page.key({VK_END}); // the 120th
    s.page.key({VK_RETURN});
    s.settle();
    CHECK(s.b.segno.count("play ") == 1 && s.b.segno.count("more 2 120") == 1);
    // Back among all kinds there are 20 again, also when more are known.
    const std::string last = s.b.segno.find_all(L"e").songs[19].id;
    s.tab(0);
    s.page.focus(4 + 5);
    s.page.key({VK_END}), s.page.key({VK_RETURN});
    CHECK(s.b.segno.done.back() == "play " + last + " 0 0");
}

TEST(search_keeps_length, "Design guide §6: when the library changes a tab stays as long as it was") {
    page_alone s(L"e", 100);
    s.tab(3);
    s.page.focus(4);
    s.page.key({VK_END});
    s.settle();
    s.b.segno.done.clear();
    s.page.changed(change::library);
    s.settle(), s.settle();
    CHECK(s.b.segno.count("search e") == 1 && s.b.segno.count("more 2 20") == 1 && s.b.segno.count("more 2 120") == 1);
}

TEST(search_nothing, "Design guide §8: a search without results says so and has no tabs; a kind without any keeps them") {
    page_alone none(L"xyzzy");
    CHECK(none.page.stops() == 0);
    page_alone s(L"tessel");
    s.tab(3);
    CHECK(s.page.stops() == 4);
    sheet paper(400, 300);
    s.b.p.use(paper.dc.Get());
    paper.draw([&] { s.page.draw(s.b.p, page_paints(standard_album)); });
    int lit = 0;
    for (int x = 0; x < 300; ++x)
        for (int y = 100; y < 300; ++y) lit += paper.green(x, y) > 100;
    CHECK(lit > 50); // "No songs found."
    s.b.p.use(nullptr);
}

TEST(tiles_columns, "Design guide §6: results stand in one to three columns") {
    CHECK(result_tiles::columns(500) == 1 && result_tiles::columns(576) == 2 && result_tiles::columns(872) == 3 && result_tiles::columns(3000) == 3);
}

// ---- With a real text field -------------------------------------------------------------------------------------------

namespace {

struct frame_window {
    stand_in segno;
    frame* f = nullptr;
    HWND window;
    std::unique_ptr<panel_window> content;
    int shortcuts = 0, remembered = 0;

    frame_window() {
        const WNDCLASSW c{.lpfnWndProc = procedure, .lpszClassName = L"foo_segno_frame_test"};
        RegisterClassW(&c);
        window = CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 1400, 900, HWND_MESSAGE, nullptr, nullptr, nullptr);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        content = std::make_unique<panel_window>(window, panel_options{
            .make = [this](painter& p, std::shared_ptr<post_box> box) {
                auto made = std::make_unique<frame>(p, segno, std::move(box), window, frame_memory{}, [this](const frame_memory&) { ++remembered; });
                f = made.get();
                f->resize(1400, 900);
                return made;
            },
            .shortcut = [this](WPARAM) { ++shortcuts; return false; }, .steered = true, .moves = false});
        SetFocus(window);
    }
    ~frame_window() {
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        content.reset();
        DestroyWindow(window);
    }
    static LRESULT CALLBACK procedure(HWND w, UINT m, WPARAM wp, LPARAM lp) {
        if (auto* const s = reinterpret_cast<frame_window*>(GetWindowLongPtrW(w, GWLP_USERDATA)); s && s->content)
            if (const auto r = s->content->message(m, wp, lp)) return *r;
        return DefWindowProcW(w, m, wp, lp);
    }
    void settle() {
        for (int i = 0; i < 5; ++i) {
            segno.pass(0.03);
            SendMessageW(window, WM_NULL, 0, 0); // time goes on with every message
            for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) DispatchMessageW(&m);
        }
    }
    HWND box() const { return GetWindow(window, GW_CHILD); }
    std::wstring in_box() const {
        wchar_t words[99]{};
        GetWindowTextW(box(), words, 99);
        return words;
    }
    // A key with others held, to whoever has the keyboard.
    void key(WPARAM code, std::initializer_list<int> held = {}) {
        BYTE keys[256]{};
        for (const int k : held) keys[k] = 0x80;
        SetKeyboardState(keys);
        SendMessageW(GetFocus(), WM_KEYDOWN, code, 0);
        settle();
        const BYTE none[256]{};
        SetKeyboardState(const_cast<BYTE*>(none));
    }
    void type(const wchar_t* words) { // in place of what is there
        key('F', {VK_CONTROL});
        for (; *words; ++words) SendMessageW(GetFocus(), WM_CHAR, static_cast<WPARAM>(*words), 0), settle();
    }
};
constexpr std::initializer_list<int> alt_gr_held{VK_CONTROL, VK_LCONTROL, VK_MENU, VK_RMENU}, ctrl_alt_held{VK_CONTROL, VK_LCONTROL, VK_MENU, VK_LMENU};

} // namespace

TEST(search_field, "Design guide §7: Ctrl+F brings the keyboard into the box, letters search, and Down, Enter and Esc lead out of it") {
    frame_window w;
    CHECK(GetFocus() == w.window);
    w.key('F', {VK_CONTROL});
    CHECK(GetFocus() == w.box());
    w.type(L"tess");
    CHECK(w.segno.count("search ") == 4 && w.segno.count("search tess") == 1 && GetFocus() == w.box());
    w.key(VK_DOWN);
    CHECK(GetFocus() == w.window);
    w.key(VK_RETURN); // the first result
    CHECK(w.segno.count("artist r-Tessel") == 1 && GetWindowTextLengthW(w.box()) == 0);
    w.f->go(-1);
    CHECK(GetWindowTextLengthW(w.box()) == 4 && w.segno.count("search ") == 5); // the page asks again, not the box
    w.type(L"r");
    CHECK(GetWindowTextLengthW(w.box()) == 1);
    w.key(VK_ESCAPE);
    CHECK(GetFocus() == w.window && GetWindowTextLengthW(w.box()) == 0 && !w.f->can_go(-1));
}

TEST(search_in_now_playing, "Design guide §7: there is no box in Now Playing, and Ctrl+F closes it") {
    frame_window w;
    w.f->show_now_playing(true);
    CHECK(!w.box());
    w.key('F', {VK_CONTROL});
    CHECK(w.box() && GetFocus() == w.box());
}

TEST(search_opens, "Design guide §7: the first letter opens the results, other words change them, and without words the page before is back") {
    frame_window w;
    w.f->open(section::albums);
    w.type(L"red");
    CHECK(w.segno.count("search r") == 3 && w.segno.count("search red") == 1);
    w.f->go(-1);
    CHECK(w.in_box().empty() && w.f->can_go(-1)); // only one page for all the words, and elsewhere the box is empty
    w.f->go(1);
    CHECK(w.in_box() == L"red");
    w.type(L" ");
    CHECK(w.in_box() == L" " && w.f->can_go(1) && GetFocus() == w.box()); // the box keeps what is typed, and the keyboard
}

TEST(search_enter, "Design guide §6: Enter opens the best result, waits for an answer that is on its way, and the keyboard goes to the page") {
    frame_window w;
    w.segno.delay = 1;
    w.type(L"tess");
    w.key(VK_RETURN);
    CHECK(w.segno.count("artist ") == 0);
    w.segno.pass(1);
    w.segno.delay = 0.02;
    w.settle();
    CHECK(w.segno.count("artist r-Tessel") == 1 && w.in_box().empty() && GetFocus() == w.window);
    w.settle();
    w.key(VK_RETURN); // its first album
    CHECK(w.segno.count("album ") == 1);
}

TEST(search_enter_left, "Design guide §6: Enter opens nothing any more once the results have been left") {
    frame_window w;
    w.segno.delay = 1;
    w.type(L"tess");
    w.key(VK_RETURN);
    w.f->go(-1);
    w.segno.pass(2);
    w.segno.delay = 0.02;
    w.settle();
    w.f->go(1);
    w.settle();
    CHECK(w.segno.count("artist ") == 0 && w.in_box() == L"tess");
}

TEST(search_failed, "Design guide §6: Enter searches again after a search that did not work") {
    frame_window w;
    w.segno.library = stand_in::mood::fails;
    w.type(L"tess");
    w.segno.library = stand_in::mood::answers;
    w.key(VK_RETURN);
    w.settle();
    CHECK(w.segno.count("search tess") == 2 && w.segno.count("artist r-Tessel") == 1);
}

TEST(alt_gr_writes, "FB-UI-06: AltGr is never a shortcut, neither foobar2000's nor the panel's, inside a text field and outside") {
    frame_window w;
    w.key('Q', alt_gr_held);
    CHECK(w.shortcuts == 0 && w.remembered == 0);
    w.key('Q', ctrl_alt_held);
    CHECK(w.shortcuts == 1 && w.remembered == 1);
    w.type(L"a");
    const int before = w.shortcuts;
    for (const auto& held : {alt_gr_held, ctrl_alt_held}) w.key('Q', held); // Windows writes @ with both
    CHECK(w.shortcuts == before && w.remembered == 1 && GetFocus() == w.box());
    w.key(VK_LEFT, {VK_MENU, VK_LMENU});
    CHECK(w.in_box().empty() && w.f->can_go(1)); // Back still works from the box
}