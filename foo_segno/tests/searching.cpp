#include "bench.h"
#include "frame_window.h"
#include "look/measures.h"
#include "sheet.h"
#include "ui/search_page.h"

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
    const int shown = s.page.stops();
    s.b.pass(0.015f), s.page.step(at_once), s.b.pass(0); // only that for the words before
    CHECK(shown > 0 && s.page.stops() == shown);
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

TEST(search_more_fails, "Design guide §6: after Segno gave no answer for more of a kind it is asked again when the user scrolls, chooses another kind, or it is back") {
    bench b({}, true, 1400, 900, 100);
    search_page page(b.f.tools(), L"e");
    page.place({0, 48, 1400, 836});
    const auto settle = [&] { for (int i = 0; i < 20; ++i) b.settle(), page.step(at_once); };
    settle();
    b.segno.library = stand_in::mood::fails;
    page.focus(3), page.key({VK_RETURN}); // the Songs
    settle();
    CHECK(b.segno.count("more") == 1);
    page.hover(point{700, 400}), page.wheel(-1);
    settle();
    CHECK(b.segno.count("more") == 2);
    page.changed(change::connection);
    settle();
    CHECK(b.segno.count("more") == 3);
    page.focus(2), page.key({VK_RETURN}); // the Albums
    settle();
    CHECK(b.segno.count("more 1 ") == 1);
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

static constexpr std::initializer_list<int> alt_gr_held{VK_CONTROL, VK_LCONTROL, VK_MENU, VK_RMENU}, ctrl_alt_held{VK_CONTROL, VK_LCONTROL, VK_MENU, VK_LMENU};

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
    w.key(VK_RETURN); // Play
    CHECK(w.segno.count("play artist r-Tessel") == 1);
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
    CHECK(w.shortcuts == 0 && w.remembered == 1);
    w.type(L"a");
    const int before = w.shortcuts;
    for (const auto& held : {alt_gr_held, ctrl_alt_held}) w.key('Q', held); // Windows writes @ with both
    CHECK(w.shortcuts == before && w.remembered == 1 && GetFocus() == w.box());
    w.key(VK_LEFT, {VK_MENU, VK_LMENU});
    CHECK(w.in_box().empty() && w.f->can_go(1)); // Back still works from the box
}

TEST(panel_keys_first, "FB-UI-06: foobar2000 has a shortcut for Ctrl+F too: the keys that the panel names are the panel's, all others are foobar2000's") {
    frame_window w;
    w.key('P', {VK_CONTROL});
    CHECK(w.shortcuts == 1);
    w.key('F', {VK_CONTROL});
    CHECK(w.shortcuts == 1 && GetFocus() == w.box());
}

TEST(panel_keys_without_use, "FB-UI-06, REQ-QUE-07: Ctrl+Alt+Right is foobar2000's until a DJ plays") {
    frame_window w;
    const std::initializer_list<int> held = {VK_CONTROL, VK_MENU};
    w.key(VK_RIGHT, held);
    CHECK(w.shortcuts == 1 && w.segno.count("skip album") == 0);
    w.segno.play_dj("liked"), w.settle();
    w.key(VK_RIGHT, held);
    CHECK(w.shortcuts == 1 && w.segno.count("skip album") == 1);
}

TEST(panel_keys_behind_dialog, "FB-UI-06: while a dialog asks, the panel's own keys do nothing, neither in the panel nor in foobar2000") {
    frame_window w;
    w.segno.play_dj("liked"), w.settle();
    w.f->tools().ask({.title = L"Delete playlist", .button = L"Delete", .run = [](std::wstring, service::life, told) {}}), w.settle();
    const part* const dialog = w.f->with_keyboard();
    const int before = w.remembered;
    for (const int code : std::initializer_list<int>{'F', 'S', VK_BACK}) w.key(static_cast<WPARAM>(code), {VK_CONTROL});
    for (const int code : std::initializer_list<int>{'Q', 'N', VK_RIGHT}) w.key(static_cast<WPARAM>(code), {VK_CONTROL, VK_MENU});
    for (const int code : {VK_LEFT, VK_RIGHT}) w.key(static_cast<WPARAM>(code), {VK_MENU});
    CHECK(w.shortcuts == 0 && w.remembered == before && w.segno.count("skip album") == 0 && w.segno.count("new queue") == 0);
    CHECK(dialog && w.f->with_keyboard() == dialog && w.f->parts().size() == 1);
    w.key(VK_ESCAPE);
    w.key('F', {VK_CONTROL});
    CHECK(w.shortcuts == 0 && GetFocus() == w.box());
}