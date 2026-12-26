#include "frame_window.h"
#include "look/measures.h"
#include "sheet.h"
#include "ui/album_view.h"
#include "ui/albums_page.h"
#include "ui/artists_page.h"
#include "ui/home_page.h"
#include "ui/news.h"

using namespace segno;

namespace {

// A page alone, without the frame around it (FB-UI-09), on the frame's tools.
template <class P>
struct alone {
    bench b;
    std::unique_ptr<P> page;
    template <class... A>
    void make(A&&... a) {
        page = std::make_unique<P>(b.f.tools(), std::forward<A>(a)...);
        page->place({0, 0, 1400, 800});
        settle();
        b.segno.done.clear();
    }
    void settle() { b.settle(), page->step(at_once); }
    void click(point at) { page->press(at, false), page->release(at); }
    void click_twice(point at) { click(at), page->press(at, true), page->release(at); }
    void tell(change c) { page->changed(c), settle(); }
};
album named(const std::string& id) { return *std::ranges::find(invented_albums(), id, &album::id); }

constexpr point first_cover{100, 160}, first_row{100, 118}; // first_row: on Artists without a shelf
constexpr point play{500, 148}, first_song{600, 208}, third_song{600, 288}, again{500, 184}, details_head{100, 450}; // on an album's page

} // namespace

TEST(home_playing_left_out, "Design guide §6: Recently played leaves out the album that plays, and so does the large cover") {
    alone<home_page> h;
    h.make();
    h.b.segno.start(0, 0, 0, true); // the first of them
    h.tell(change::live);
    h.click(first_cover);
    CHECK(h.b.segno.count("album a-11") == 1 && h.b.segno.count("album a-light") == 0);
}

TEST(home_fails, "REQ-BRW-02: a Home that could not load says so, and Try Again brings it; what is there stays") {
    alone<home_page> h;
    h.b.segno.library = stand_in::mood::fails;
    h.make();
    CHECK(h.page->stops() == 1);
    h.b.segno.library = stand_in::mood::answers;
    h.page->focus(0);
    h.page->key({VK_RETURN});
    h.settle();
    CHECK(h.page->stops() > 5);
    h.b.segno.library = stand_in::mood::fails;
    h.tell(change::library);
    CHECK(h.page->stops() > 5);
}

TEST(artists_played, "Design guide §6: Artists begins with those played last, also the one that plays; without an answer all by name stand alone") {
    alone<artists_page> a;
    a.make();
    const auto& all = a.b.segno.all;
    const std::string last = "artist " + all.front().by.front().artist_id, by_name = "artist " + std::ranges::min_element(all, {}, &album::artist_name)->by.front().artist_id;
    a.b.segno.start(0, 0, 0, true); // the first of them
    a.tell(change::live);
    a.click(first_cover);
    CHECK(last != by_name && a.b.segno.count(last) == 1);

    alone<artists_page> b;
    b.b.segno.recent = stand_in::mood::fails;
    b.make();
    b.click(first_row);
    CHECK(b.b.segno.count(by_name) == 1);
    b.b.segno.recent = stand_in::mood::answers;
    b.tell(change::connection);
    b.click(first_cover);
    CHECK(b.b.segno.count(last) == 1);

    alone<artists_page> c;
    c.b.segno.played_later = 1;
    c.make();
    c.click(first_cover);
    CHECK(c.b.segno.done.empty()); // both parts come together
    c.b.segno.pass(1), c.settle();
    c.click(first_cover);
    CHECK(c.b.segno.count(last) == 1);
}
TEST(album_songs, "REQ-P-05: on an album's page a double click plays from that song on, and Play the album or from where it was left") {
    alone<album_view> a;
    a.make(named("a-green"));
    a.click(first_song);
    CHECK(a.b.segno.count("play") == 0);
    a.click_twice(third_song);
    CHECK(a.b.segno.count("play a-green 2 0") == 1);
    a.tell(change::live);
    a.click(play); // it plays already
    CHECK(a.b.segno.count("press") == 1 && a.b.segno.count("play") == 1);

    alone<album_view> left;
    left.make(named("a-15"));
    left.click(play);
    CHECK(left.b.segno.count("play a-15 3 40000") == 1);
}

TEST(album_fails, "REQ-BRW-04: an album that could not load has Try Again and comes with the connection; one that is gone has not") {
    alone<album_view> a;
    a.b.segno.library = stand_in::mood::fails;
    a.make(named("a-green"));
    a.click_twice(first_song);
    CHECK(a.b.segno.count("play") == 0);
    a.b.segno.library = stand_in::mood::gone;
    a.click(again);
    a.settle();
    CHECK(a.b.segno.count("album") == 1);
    a.click(again);
    CHECK(a.b.segno.count("album") == 1);
    a.b.segno.library = stand_in::mood::answers;
    a.tell(change::connection);
    a.click_twice(first_song);
    CHECK(a.b.segno.count("play a-green 0 0") == 1);
}

TEST(album_details, "REQ-BRW-04: Details fold, and that is remembered for all albums") {
    alone<album_view> a;
    a.make(named("a-green"));
    a.click(details_head);
    CHECK(a.b.remembered.details_folded && a.b.f.tools().memory.details_folded);
    a.click(details_head);
    CHECK(!a.b.remembered.details_folded && a.b.times == 2);
}

TEST(album_colour, "REQ-COL-01: an album's page has its album's colour at once, and waits for it when it is not known") {
    bench b;
    CHECK(album_view(b.f.tools(), named("a-green")).coloured_by() == cover_id{"green"});
    CHECK(album_view(b.f.tools(), {.id = "a-green"}).coloured_by().id.empty());
}

TEST(albums_orders, "REQ-BRW-03: another order is asked for and remembered, and what comes late for the one before is not shown") {
    alone<albums_page> a;
    a.make();
    const auto choose = [&](album_order o) { a.page->focus(static_cast<int>(o)), a.page->key({VK_RETURN}); };
    choose(album_order::added); // is chosen already
    CHECK(a.b.times == 0);
    choose(album_order::title);
    a.b.segno.delay = 0.1;
    choose(album_order::released);
    a.b.segno.delay = 0.02;
    choose(album_order::title);
    CHECK(a.b.remembered.order == album_order::title);
    a.settle();
    a.click(first_cover);
    CHECK(a.b.segno.count("album a-17") == 1); // Amber Range
}

TEST(albums_order_fails, "REQ-BRW-03: under an order that could not load the albums of the one before do not stay") {
    alone<albums_page> a;
    a.make();
    a.b.segno.library = stand_in::mood::fails;
    a.page->focus(static_cast<int>(album_order::title)), a.page->key({VK_RETURN});
    a.settle();
    a.click(first_cover);
    CHECK(a.b.segno.count("album ") == 0);
    a.tell(change::connection);
    CHECK(a.b.segno.count("albums 4") == 2); // it is still the one that is wanted
}

TEST(news_line, "REQ-SES-07: while Segno does not answer a line says so and has Try Again; what did not work is said for some seconds") {
    bench b;
    news n(b.f.tools());
    n.lay(0, 1400, 800);
    CHECK(!n.seen());
    b.segno.state = connection::no_answer;
    n.changed(change::connection);
    n.focus(0);
    CHECK(n.seen() && n.key({VK_RETURN}) && b.segno.count("try again") == 1);
    b.segno.said = L"The rating was not saved.";
    n.changed(change::notice);
    n.key({VK_RETURN});
    CHECK(b.segno.count("try again") == 1);
    b.segno.state = connection::online;
    n.changed(change::connection);
    CHECK(n.seen() && near_to(n.step({1}), measure::news_rest - 1));
    n.step({measure::news_rest});
    CHECK(!n.seen());
}

// ---- Sign-in ----------------------------------------------------------------------------------------------------------

namespace {

// The frame in a window that nobody sees, so that its text fields exist.
struct signed_out {
    HWND window = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 1000, 800, HWND_MESSAGE, nullptr, nullptr, nullptr);
    painter p;
    stand_in segno{27, false};
    std::shared_ptr<post_box> box = std::make_shared<post_box>([] {});
    std::unique_ptr<frame> f = std::make_unique<frame>(p, segno, box, frame_host{.window = window});
    std::vector<HWND> fields; // address, name, password

    signed_out() { find(); }
    void find() {
        f->resize(1000, 800);
        f->step(at_once);
        fields.clear();
        const auto top = [](HWND w) { RECT r{}; GetWindowRect(w, &r); return r.top; };
        for (HWND w = GetWindow(window, GW_CHILD); w; w = GetWindow(w, GW_HWNDNEXT)) fields.push_back(w);
        std::ranges::sort(fields, {}, top);
    }
    ~signed_out() {
        f.reset();
        DestroyWindow(window);
    }
    void type(const wchar_t* address, const wchar_t* user, const wchar_t* password) {
        const wchar_t* all[] = {address, user, password};
        for (size_t i = 0; i < 3; ++i) SetWindowTextW(fields[i], all[i]);
    }
    std::wstring in(size_t field) const {
        wchar_t words[99]{};
        GetWindowTextW(fields[field], words, 99);
        return words;
    }
    void key(size_t field, WPARAM code) {
        SetFocus(fields[field]);
        SendMessageW(fields[field], WM_KEYDOWN, code, 0);
        box->deliver();
        f->step(at_once);
    }
    void settle() {
        for (int i = 0; i < 5; ++i) segno.pass(0.03), box->deliver(), f->step(at_once);
    }
};

} // namespace

TEST(sign_in_way, "FB-SES-01, FB-SES-03: Enter goes on to the next empty field, signs in from the last one, and then the fields are gone") {
    signed_out s;
    CHECK(s.fields.size() == 3);
    s.type(L"https://music.example:7440", L"", L"");
    s.key(0, VK_RETURN);
    CHECK(GetFocus() == s.fields[1]);
    s.type(L"https://music.example:7440", L"hanna", L"");
    s.key(1, VK_RETURN);
    CHECK(GetFocus() == s.fields[2] && s.segno.count("sign in") == 0);
    s.type(L"https://music.example:7440", L"hanna", L"right");
    s.key(2, VK_RETURN);
    s.key(2, VK_RETURN); // it runs already
    CHECK(s.segno.count("sign in") == 1);
    s.settle();
    s.find();
    CHECK(s.fields.size() == 1 && s.in(0).empty()); // the search
}

TEST(sign_in_waits, "FB-SES-01, FB-UI-06: the first empty field gets the letters with the panel, and never takes them from elsewhere") {
    signed_out s;
    const HWND elsewhere = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 10, 10, HWND_MESSAGE, nullptr, nullptr, nullptr);
    const auto panel_gets_it = [&] { SetFocus(s.window), s.f->keyboard(true); };
    SetFocus(elsewhere);
    s.segno.state = connection::online;
    s.segno.tell(change::connection);
    s.settle();
    s.segno.sign_out();
    s.settle();
    CHECK(GetFocus() == elsewhere);
    s.find();
    panel_gets_it();
    CHECK(s.fields.size() == 3 && GetFocus() == s.fields[0]);
    SetFocus(elsewhere);
    signed_out first;
    CHECK(GetFocus() == elsewhere);
    SetFocus(first.window), first.f->keyboard(true);
    CHECK(GetFocus() == first.fields[0]);
    DestroyWindow(elsewhere);
}

TEST(sign_in_refused, "FB-SES-02: the page says when Segno has signed this PC out, under the password, and only then") {
    const auto red_under_password = [](bool refused) {
        signed_out s;
        sheet paper(1000, 800);
        s.p.use(paper.dc.Get());
        s.segno.refused = refused;
        s.segno.state = connection::online;
        s.segno.tell(change::connection);
        s.settle();
        s.segno.sign_out();
        s.settle();
        paper.draw([&] { s.f->draw(); });
        int red = 0;
        for (int y = 0; y < 800; ++y)
            for (int x = 300; x < 700; ++x) red += paper.red(x, y) > paper.green(x, y) + 60;
        return red;
    };
    CHECK(red_under_password(false) == 0);
    CHECK(red_under_password(true) > 50);
}

TEST(sign_in_faults, "FB-SES-02: a fault is at the field it belongs to, and all but the password stays") {
    using enum sign_in_fault;
    for (const auto& [fault, field] : {std::pair{bad_address, 0}, {not_segno, 0}, {no_answer, 0}, {app_too_old, 0}, {server_too_old, 0},
             {wrong_credentials, 2}, {too_many_attempts, 2}, {other, 2}}) {
        signed_out s;
        s.segno.fault = fault;
        s.type(L"music", L"hanna", L"wrong");
        s.key(1, VK_RETURN);
        s.settle();
        CHECK(GetFocus() == s.fields[static_cast<size_t>(field)]);
        CHECK(s.in(0) == L"music" && s.in(1) == L"hanna" && s.in(2).empty());
    }
}

TEST(sign_in_cancel, "FB-SES-02: Esc ends a sign-in that takes long; what was typed stays, and a late answer changes nothing") {
    signed_out s;
    s.segno.fault = sign_in_fault::wrong_credentials;
    s.type(L"music", L"hanna", L"wrong");
    s.key(0, VK_RETURN);
    s.key(0, VK_ESCAPE);
    CHECK(s.segno.count("cancel") == 1);
    s.settle();
    CHECK(s.in(2) == L"wrong");
    s.key(0, VK_RETURN);
    CHECK(s.segno.count("sign in") == 2);
}

TEST(sign_in_keys, "FB-SES-01, FB-SES-03: Tab and Shift+Tab go from field to field, Enter goes on and Esc cancels, also from foobar2000's message loop") {
    frame_window w(false, false);
    w.settle();
    std::vector<HWND> fields; // address, name, password
    for (HWND one = w.box(); one; one = GetWindow(one, GW_HWNDNEXT)) fields.push_back(one);
    std::ranges::sort(fields, {}, [](HWND one) { RECT r{}; GetWindowRect(one, &r); return r.top; });
    CHECK(fields.size() == 3);
    const auto at = [&](size_t field) { return GetFocus() == fields[field]; };
    SetFocus(fields[0]), w.settle();
    w.key(VK_TAB);
    CHECK(at(1));
    w.key(VK_TAB);
    CHECK(at(2));
    w.key(VK_TAB, {VK_SHIFT});
    CHECK(at(1));
    for (const HWND one : fields) SetWindowTextW(one, one == fields[2] ? L"" : L"x");
    w.key(VK_RETURN);
    CHECK(at(2));
    SetWindowTextW(fields[2], L"x");
    w.segno.delay = 9;
    w.key(VK_RETURN);
    CHECK(w.segno.count("sign in") == 1);
    w.key(VK_ESCAPE);
    CHECK(w.segno.count("cancel") == 1);
}

TEST(shadow_whole, "FB-UI-03: the shadow of an album's cover ends softly at the left, with no edge") {
    bench b({}, true, 900, 608);
    b.f.open(std::make_unique<album_view>(b.f.tools(), named("a-green")));
    sheet s(900, 608);
    b.p.use(s.dc.Get());
    for (int i = 0; i < 3; ++i) s.draw([&] { b.f.draw(); }), b.settle();
    s.draw([&] { b.f.draw(); });
    CHECK(s.red(30, 300) < s.red(1, 300) - 10);
    for (int x = 1; x < 30; ++x) CHECK(std::abs(s.red(x, 300) - s.red(x + 1, 300)) <= 3);
}

TEST(shadow_clear_of_bars, "FB-UI-03: the cover's drop shadow stays clear of the navigation bar on album pages and the titlebar in Now Playing") {
    // Album view on a light cover: pixels right below the navigation bar (y = 48) must match the flat ground.
    {
        bench b({}, true, 1200, 800);
        b.f.open(std::make_unique<album_view>(b.f.tools(), named("a-light")));
        sheet s(1200, 800);
        b.p.use(s.dc.Get());
        for (int i = 0; i < 3; ++i) s.draw([&] { b.f.draw(); }), b.settle();
        s.draw([&] { b.f.draw(); });
        const int flat = s.red(1100, 48);
        for (int x = 20; x < 450; x += 4) CHECK(std::abs(s.red(x, 48) - flat) <= 1);
    }
    // Now Playing at maximum cover size (1600x968): pixels right below the titlebar (y = 0) must match the flat ground.
    {
        bench b({}, true, 1600, 968);
        b.segno.start(0, 0, 0, true); // a-light
        b.segno.tell(change::live);
        b.f.show_now_playing(true);
        sheet s(1600, 968);
        b.p.use(s.dc.Get());
        for (int i = 0; i < 3; ++i) s.draw([&] { b.f.draw(); }), b.settle();
        s.draw([&] { b.f.draw(); });
        const int flat = s.red(1500, 0);
        for (int x = 100; x < 900; x += 4) CHECK(std::abs(s.red(x, 0) - flat) <= 1);
    }
}
