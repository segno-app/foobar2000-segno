#include "bench.h"
#include "choose.h"
#include "sheet.h"
#include "ui/album_view.h"
#include "ui/artist_view.h"
#include "ui/menus.h"
#include "ui/playlist_view.h"

using namespace segno;

namespace {

// A page by itself, with the menus that its buttons open.
template <class P>
struct with_menus {
    bench b;
    menu opened;
    rect where{};
    page_tools tools;
    std::unique_ptr<P> page;
    with_menus() : tools(b.f.tools()) {
        tools.show_menu = [this](menu m, const rect& button) { opened = std::move(m), where = button; };
    }
    template <class K>
    void make(const K& known) {
        page = std::make_unique<P>(tools, known);
        shown();
    }
    void shown() {
        page->place({0, 0, 1400, 800});
        settle();
        b.segno.done.clear();
    }
    void settle() { b.settle(), page->step(at_once); }
    void press(int stop) { page->focus(stop), page->key({VK_RETURN}); }
};
playlist list_of(const bench& b, size_t n) { return b.segno.lists[n]; }

// Tab goes to Delete, which stands before Cancel.
void say_yes(bench& b) { b.f.tab(true), b.f.key({VK_RETURN}), b.settle(); }

} // namespace

TEST(playlist_plays, "Design guide §8: Play on a playlist's page pauses what was started from it, and a song starts it there") {
    with_menus<playlist_view> a;
    a.make(list_of(a.b, 0));
    CHECK(a.page->stops() == 5 && a.page->first_stop() == 0); // Play, its menu, Shuffle, more, the songs
    a.press(0);
    CHECK(a.b.segno.count("play p1") == 1);
    a.page->changed(change::live);
    a.press(0);
    CHECK(a.b.segno.count("play p1") == 1 && a.b.segno.now.state == live::state::paused);
    a.page->focus(4);
    a.page->key({VK_DOWN}), a.page->key({VK_RETURN});
    CHECK(a.b.segno.count("play p1") == 2 && a.b.segno.now.current == 1);
}

TEST(playlist_twice, "Design guide §5: of a song that is in the playlist twice only the one that plays has the sign") {
    with_menus<playlist_view> a;
    a.make(list_of(a.b, 0));
    sheet s(1400, 800);
    a.b.p.use(s.dc.Get());
    a.page->focus(4);
    const rect first = a.page->focus_place();
    a.page->key({VK_END});
    const rect last = a.page->focus_place();
    const auto coloured = [&](const rect& row) { // beside the cover, in the title's line: only the sign has the accent
        int all = 0;
        for (int y = static_cast<int>(row.top); y < static_cast<int>(centre(row).y); ++y)
            for (int x = static_cast<int>(row.left) + 60; x < static_cast<int>(row.left) + 160; ++x) all += std::abs(s.red(x, y) - s.green(x, y));
        return all > 500;
    };
    const colour white = colour::from_rgb(255, 255, 255), black = colour::from_rgb(0, 0, 0), green = colour::from_rgb(0, 255, 0);
    for (const size_t plays : {0, 8}) {
        a.b.segno.play(service::playlist_id{"p1"}, plays, 0);
        a.page->changed(change::live);
        s.draw([&] { a.page->draw(a.b.p, page_paints({black, white, green})); });
        CHECK(coloured(first) == (plays == 0) && coloured(last) == (plays == 8));
    }
}

TEST(playlist_menus, "Design guide §8, REQ-BRW-12: beside Play are the other ways to play, and Delete stands only in the menu of the user's own") {
    with_menus<playlist_view> a;
    a.make(list_of(a.b, 0));
    a.press(1);
    CHECK(words_of(a.opened) == L"Play next, Add to queue" && a.where.top > 90 && height(a.where) == measure::button);
    a.b.segno.play(service::playlist_id{"p1"}, 0, 0);
    a.page->changed(change::live);
    a.press(1);
    CHECK(words_of(a.opened) == L"Play from start, Play next, Add to queue");
    a.press(3);
    CHECK(words_of(a.opened) == L"Pause, Play from start, Shuffle, Play next, Add to queue, -, Delete playlist…");
    CHECK(words_of(a.page->menu_at(point{500, 60})) == words_of(a.opened) && words_of(a.page->menu_at(point{100, 100})) == words_of(a.opened));

    with_menus<playlist_view> other;
    other.make(list_of(other.b, 1));
    CHECK(other.page->stops() == 4);
}

TEST(playlist_empty, "Design guide §6: on the page of an empty playlist Play, its menu and Shuffle are off, and it can still be deleted") {
    with_menus<playlist_view> a;
    a.make(list_of(a.b, 2));
    for (const int stop : {0, 1, 2}) a.press(stop);
    CHECK(a.b.segno.done.empty() && a.opened.empty());
    a.press(3);
    CHECK(words_of(a.opened) == L"Delete playlist…");
}

TEST(playlist_gone, "A playlist that Segno does not have any more says so, without Try Again") {
    with_menus<playlist_view> a;
    a.make(playlist{.id = "none", .name = L"None"});
    CHECK(a.page->stops() == 0);
}

TEST(album_ways, "REQ-BRW-04: an album's page offers Play from Start also while it plays") {
    with_menus<album_view> a;
    a.make(a.b.segno.all[0]);
    a.b.segno.play(service::album_id{a.b.segno.all[0].id}, 2, 5000);
    a.page->changed(change::live);
    a.press(a.page->first_stop() + 1);
    CHECK(words_of(a.opened) == L"Play from start, Play next, Add to queue");
    choose(a.opened, L"Play from start");
    CHECK(a.b.segno.now.current == 0);
}

TEST(start_narrow, "Design guide §12: without room Shuffle has only its sign, and then Resume Song 12 says Resume; while the album plays nothing moves") {
    bench b;
    start_buttons s(b.f.tools(), {});
    s.show(L"Resume song 12", true, true, 12);
    s.lay(0, 0, 600);
    const float full = width(s.area());
    const auto shuffle_tip = [&] { return s.hover(point{width(s.area()) - 50, 10}), s.tip().words; };
    CHECK(s.widest() == full && shuffle_tip().empty());
    s.lay(0, 0, full - 1);
    const float less = width(s.area());
    CHECK(less < full - 30 && shuffle_tip() == L"Shuffle");
    s.show(L"Pause", true, true, 12);
    s.lay(0, 0, full - 1);
    CHECK(s.widest() == full && shuffle_tip() == L"Shuffle");
    s.show(L"Resume song 12", true, true, 12);
    s.lay(0, 0, less - 1);
    CHECK(width(s.area()) < less - 20 && s.told(0).name == L"Resume song 12");
}

// ---- Deleting ---------------------------------------------------------------------------------------------------------

TEST(playlist_delete, "REQ-BRW-12: a playlist is deleted after a question, as the version that was seen; its pages go, and Back does not lead to them") {
    bench b;
    const playlist l = list_of(b, 0);
    const auto show = [&] { b.f.tools().open(std::make_unique<playlist_view>(b.f.tools(), l)), b.settle(); };
    show();
    b.f.tools().open(std::make_unique<album_view>(b.f.tools(), b.segno.all[3]));
    show();
    b.segno.done.clear();
    choose(playlist_menu(b.f.tools(), l), L"Delete playlist…");
    b.settle();
    CHECK(b.f.key({VK_RETURN}) && b.segno.count("delete") == 0); // Cancel had the keyboard
    choose(playlist_menu(b.f.tools(), l), L"Delete playlist…");
    b.settle();
    say_yes(b);
    CHECK(b.segno.count("delete p1 7") == 1 && b.f.can_go(-1) && !b.f.can_go(1) && b.segno.count("album " + b.segno.all[3].id) == 2); // shown again, and the library is another
    b.f.go(-1);
    CHECK(!b.f.can_go(-1) && b.f.can_go(1)); // only Home and the album are left
}

TEST(playlist_delete_changed, "REQ-BRW-12: a playlist that was changed meanwhile stays, with its page, and a line says so") {
    bench b;
    const playlist l = list_of(b, 0);
    b.f.tools().open(std::make_unique<playlist_view>(b.f.tools(), l));
    b.settle();
    b.segno.deleting = outcome::changed;
    choose(playlist_menu(b.f.tools(), l), L"Delete playlist…");
    b.settle();
    b.f.tab(true), b.f.key({VK_RETURN});
    b.segno.done.clear();
    b.settle();
    CHECK(b.f.can_go(-1) && !b.f.key({VK_ESCAPE}) && b.segno.count("playlist p1") == 1); // the question has gone, the page read again
}

TEST(stack_drop, "REQ-BRW-12: pages that are taken out leave the one before in front, and the last one stays") {
    struct one : page {};
    page_stack s(std::make_unique<one>(), section::home);
    const page* const home = &s.top();
    s.open(std::make_unique<one>());
    const page* const second = &s.top();
    s.open(std::make_unique<one>());
    const page* const third = &s.top();
    s.go(-1);
    CHECK(s.drop([&](const page& p) { return &p == home; }).size() == 1 && &s.top() == second && !s.can_go(-1) && s.can_go(1));
    s.go(1);
    CHECK(s.drop([&](const page& p) { return &p == third; }).size() == 1 && &s.top() == second && !s.can_go(1));
    CHECK(s.drop([](const page&) { return true; }).empty() && &s.top() == second);
}

TEST(artist_starts, "Design guide §8: Play on an artist's page pauses while a song of theirs plays; beside it are the other ways and Shuffle") {
    with_menus<artist_view> a;
    const auto artists = [&](const std::string& id) { return std::ranges::count_if(a.b.segno.all, [&](const album& one) { return artist_of(one.by) == id; }); };
    const auto& all = a.b.segno.all;
    const auto other = std::ranges::find_if(all, [&](const album& one) { return artist_of(one.by) != a.b.segno.now.now->artist_id && artists(artist_of(one.by)) > 1; });
    const std::string id = artist_of(other->by);
    a.page = std::make_unique<artist_view>(a.tools, id, other->artist_name);
    a.page->place({0, 0, 1400, 800});
    a.press(0);
    CHECK(a.b.segno.count("play artist") == 0); // the albums have not come
    a.shown();
    CHECK(a.page->first_stop() == 0 && a.page->stops() == 6); // Play, its menu, Shuffle, the order, the albums, the details
    a.press(0);
    CHECK(a.b.segno.count("play artist " + id + " 0") == 1);
    a.press(1);
    CHECK(words_of(a.opened) == L"Play newest, Play best rated, Play next, Add to queue" && a.where.top > 70 && height(a.where) == measure::button);
    a.press(2);
    CHECK(a.b.segno.done.back() == "play artist " + id + " 0 mixed");
    a.b.segno.start(static_cast<size_t>(other - all.begin()), 0, 0, true);
    a.page->changed(change::live);
    a.press(0);
    CHECK(a.b.segno.now.state == live::state::paused && a.b.segno.count("play artist") == 2);
}
