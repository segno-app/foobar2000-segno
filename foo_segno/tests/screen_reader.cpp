#include "frame_window.h"
#include "ui/album_view.h"
#include "ui/artist_view.h"
#include "ui/playlist_view.h"

#include <set>

using namespace segno;
using role = spoken::role;

namespace {

// All that a screen reader finds in a frame.
struct thing {
    part* in;
    int stop, row;
    spoken says;
};
std::vector<thing> things(frame& f) {
    std::vector<thing> all;
    for (part* p : f.parts())
        for (int stop = 0; stop < p->stops(); ++stop) {
            all.push_back({p, stop, -1, p->told(stop)});
            for (int row = 0; row < p->told(stop).rows; ++row) all.push_back({p, stop, row, p->told(stop, row)});
        }
    return all;
}
struct reader : bench {
    using bench::bench;
    thing find(std::wstring_view name) { // this name, or the first that begins so
        const auto all = things(f);
        auto it = std::ranges::find_if(all, [&](const thing& t) { return t.says.name == name; });
        if (it == all.end()) it = std::ranges::find_if(all, [&](const thing& t) { return t.says.name.starts_with(name); });
        CHECK(it != all.end());
        return it == all.end() ? all.front() : *it;
    }
    bool has(std::wstring_view name) {
        return std::ranges::any_of(things(f), [&](const thing& t) { return t.says.name.starts_with(name); });
    }
    void use(std::wstring_view name) {
        use(find(name));
    }
    void use(const thing& t) {
        static_cast<root&>(f).use(*t.in, t.stop, t.row);
        settle();
    }
    // What has the keyboard, with its row.
    spoken here() {
        const part* const has = f.with_keyboard();
        if (!has) return {};
        const spoken s = has->told(has->focused());
        return s.is == role::list ? has->told(has->focused(), s.row) : s;
    }
    std::vector<said_words> told() {
        auto all = f.said();
        std::erase_if(all, [](const said_words& one) { return one.words.empty(); });
        return all;
    }
    std::vector<std::wstring> said() {
        std::vector<std::wstring> all;
        for (const auto& one : told()) all.push_back(one.words);
        return all;
    }
    template <class P, class... A>
    void open(A... of) { f.tools().open(std::make_unique<P>(f.tools(), std::move(of)...)), settle(); }
};
album album_named(const bench& b, std::string_view id) { return *std::ranges::find(b.segno.all, id, &album::id); }

void check_all(reader& b, const char* where) {
    const auto all = things(b.f);
    bool good = !all.empty();
    for (const thing& t : all) good &= t.says.is != role::none && !t.says.name.empty();
    if (!good) std::printf("  on: %s\n", where);
    CHECK(good);
}

} // namespace
TEST(all_named, "FB-UI-06: everything that the Tab key reaches has a kind and a name, and so has every row, on every page") {
    reader b;
    check_all(b, "Home");
    b.f.open(section::artists), b.settle();
    check_all(b, "Artists");
    b.f.open(section::albums), b.settle();
    check_all(b, "Albums");
    b.open<album_view>(album_named(b, "a-red"));
    check_all(b, "an album");
    b.open<artist_view>(b.segno.all[0].by.front().artist_id, b.segno.all[0].artist_name);
    check_all(b, "an artist");
    b.open<playlist_view>(b.segno.lists[0]);
    check_all(b, "a playlist");
    b.open<search_page>(std::wstring(L"e"));
    check_all(b, "results");
    b.f.show_queue(true), b.settle();
    check_all(b, "with the queue");
    b.f.show_now_playing(true), b.settle();
    check_all(b, "Now Playing");
    b.segno.play_dj("liked"), b.segno.play_on("phone"), b.settle();
    check_all(b, "Now Playing with a DJ on another device");
    b.f.show_now_playing(false);
    for (const wchar_t* flyout : {L"DJ", L"Queues", L"Play on"}) {
        b.use(flyout);
        check_all(b, "a flyout");
        b.f.key({VK_ESCAPE});
    }
    b.f.command({'S', true}), b.settle();
    check_all(b, "a question");
    b.f.key({VK_ESCAPE});
    b.segno.empty(), b.settle();
    check_all(b, "an empty queue");
    b.segno.library = stand_in::mood::fails;
    b.segno.state = connection::no_answer, b.segno.tell(change::connection), b.settle();
    b.f.open(section::artists), b.settle();
    check_all(b, "no answer");
    reader out({}, false);
    check_all(out, "the sign-in");
}

TEST(told_states, "FB-UI-06, design guide §11: what is on, chosen, open or not to be used is told, and not only drawn") {
    reader b;
    CHECK(b.find(L"Home").says.is == role::tab && b.find(L"Home").says.chosen == true && b.find(L"Artists").says.chosen == false);
    CHECK(b.find(L"Artists").says.place == 2 && b.find(L"Artists").says.of == 3);
    CHECK(!b.find(L"Back").says.on && b.find(L"Back").says.keys == L"Alt+Left");
    CHECK(b.find(L"Shuffle").says.is == role::toggle && b.find(L"Shuffle").says.chosen == false);
    b.use(L"Shuffle");
    CHECK(b.find(L"Shuffle").says.chosen == true);
    CHECK(b.find(L"Repeat").says.chosen == false);
    b.use(L"Repeat");
    CHECK(b.find(L"Repeat the queue").says.chosen == true);
    CHECK(b.find(L"Queue").says.chosen == false);
    b.use(L"Queue");
    CHECK(b.find(L"Queue").says.chosen == true);
    b.use(L"Pause");
    CHECK(!b.has(L"Pause"));
    b.open<album_view>(album_named(b, "a-red"));
    CHECK(b.f.parts()[3]->name() == L"The Long Red Hour");
    const spoken open = b.find(L"Details").says;
    b.use(L"Details");
    CHECK(open.is == role::fold && open.chosen == true && open.name != L"Details" && b.find(L"Details").says.chosen == false && b.find(L"Details").says.name == L"Details");
    b.use(L"Queues");
    CHECK(b.find(L"The Long Red Hour").says.chosen == true && b.find(L"Sunday walk").says.name == L"Sunday walk · 17 minutes ago · Pixel 9" && b.find(L"New queue").says.keys == L"Ctrl+Backspace");
}

TEST(told_play, "Design guide §8: on the pages of albums and artists the word on Play is told in full and follows what plays") {
    reader b;
    const album& red = album_named(b, "a-red");
    b.open<artist_view>(red.by.front().artist_id, red.artist_name);
    const auto word = [&] { return b.f.parts()[3]->told(0).name; };
    CHECK(word() == L"Pause");
    b.segno.press(service::button::pause), b.settle();
    CHECK(word() == L"Resume");
    start_buttons narrow(b.f.tools(), {});
    narrow.show(L"Resume song 10", true, false);
    narrow.lay(0, 0, 10);
    CHECK(narrow.told(0).name == L"Resume song 10" && narrow.told(2).name == L"Shuffle");
}

TEST(told_rows, "FB-UI-06, design guide §4, §5: a cover and a song say their facts and the state that their marks show") {
    reader b({.queue_open = true});
    b.segno.jump(3), b.settle();
    const spoken song = b.find(b.segno.now.now->title + L" · ").says;
    CHECK(song.is == role::row && song.name.ends_with(L" · Playing") && song.place == 5 && song.of == 20); // after its album's heading
    b.segno.press(service::button::pause), b.settle();
    b.segno.now.elsewhere = L"Pixel 9", b.segno.tell(change::live), b.settle();
    CHECK(b.find(b.segno.now.now->title + L" · ").says.name.ends_with(L" · Paused on Pixel 9"));
    b.segno.now.lost = live::lost_device{L"Pixel 9", device_kind::phone}, b.segno.tell(change::live), b.settle();
    CHECK(b.find(b.segno.now.now->title + L" · ").says.name.ends_with(L" · Paused, Pixel 9 is offline"));
    b.f.open(section::albums), b.settle();
    std::set<std::wstring> found;
    for (const thing& t : things(b.f))
        for (const wchar_t* words : {L"Unfinished, ", L" star", L"Paused, Pixel 9 is offline"})
            if (t.says.name.find(words) != std::wstring::npos) found.insert(words);
    CHECK(found.size() == 3);
}

TEST(told_use, "FB-UI-06: a screen reader does what a click does, and the keyboard goes along to what opens") {
    reader b;
    b.use(L"Albums");
    const auto all = things(b.f);
    const thing cover = *std::ranges::find(all, role::row, [](const thing& t) { return t.says.is; });
    b.use(cover);
    CHECK(b.f.parts()[3]->name() == cover.says.name.substr(0, cover.says.name.find(L" · ")));
    CHECK(b.f.with_keyboard() == b.f.parts()[3] && b.here().name.starts_with(L"Play"));
    b.segno.done.clear();
    b.use(L"Next");
    CHECK(b.segno.count("press") == 1);
    b.use(L"DJ");
    CHECK(b.f.parts().size() == 1 && b.here().is == role::row);
    b.use(b.find(L"Liked").says.name);
    CHECK(b.segno.count("dj liked") == 1 && b.f.parts().size() > 1);
    b.segno.empty(), b.settle();
    b.segno.done.clear();
    b.use(L"Previous");
    CHECK(b.segno.done.empty()); // it cannot be used
}

TEST(told_sliders, "FB-UI-06: volume, place, rating and the queue's width say their value and take another one") {
    reader b({.queue_open = true});
    const auto set = [&](std::wstring_view name, double to) {
        const thing t = b.find(name);
        CHECK(t.says.is == role::slider && t.says.least <= t.says.now && t.says.now <= t.says.most && t.says.step > 0);
        t.in->set(t.stop, to), b.settle();
        return b.find(name).says;
    };
    CHECK(b.find(L"Volume").says.value == L"68 %" && set(L"Volume", 25).value == L"25 %" && near_to(b.segno.volume(), 0.25f));
    CHECK(set(L"Seek", 60).value.starts_with(L"1:00 of ") && b.segno.count("seek 60000") == 1);
    const spoken width = b.find(L"Resize queue").says;
    CHECK(set(L"Resize queue", width.least).now == width.least && b.remembered.queue_width == static_cast<float>(width.least));
    CHECK(set(L"Resize queue", width.most).now == width.most);
    b.open<album_view>(album_named(b, "a-23"));
    CHECK(set(L"Album rating", 2).value == L"2 of 5" && b.segno.count("rate a-23 2") == 1);
    CHECK(set(L"Album rating", 0).value == L"None");
}

TEST(told_places, "FB-UI-06: a thing is told where it is drawn, also after scrolling, and what is out of sight has no place") {
    reader b;
    b.f.open(section::albums), b.settle();
    const auto rows = [&] {
        auto all = things(b.f);
        std::erase_if(all, [](const thing& t) { return t.says.is != role::row; });
        return all;
    };
    const thing first = rows().front(), last = rows().back();
    CHECK(width(first.says.at) > 0 && width(last.says.at) == 0);
    b.f.go_to(*last.in, last.stop, last.row), b.f.step(at_once);
    CHECK(b.here().name == last.says.name && height(rows().front().says.at) == 0);
    const rect at = rows().back().says.at;
    CHECK(height(at) > 50 && at.bottom <= 900 - measure::player);
    const auto there = b.f.told_at(centre(at)), beside = b.f.told_at({5, 400}), menu = b.f.told_at(centre(b.find(L"Menu").says.at));
    CHECK(there.of == last.in && there.stop == last.stop && there.row == last.row && beside.of == last.in && beside.stop == -1);
    CHECK(menu.of->told(menu.stop).name == L"Menu");
    b.click(centre(at)), b.settle();
    CHECK(b.f.parts()[3]->name() == last.says.name.substr(0, last.says.name.find(L" · ")));
}

TEST(told_shelf, "FB-UI-06: of a shelf the covers are told that are shown, as the arrow keys reach them") {
    reader b;
    const auto list = [&] { return b.find(L"New in library").says; };
    const thing before = b.find(L"New in library");
    const std::wstring was = before.in->told(before.stop, 0).name;
    CHECK(list().rows > 1 && list().rows < 27);
    b.use(L"Next in New in library");
    const thing now = b.find(L"New in library");
    CHECK(now.in->told(now.stop, 0).name != was && now.in->told(now.stop, 0).place == 1 && b.find(L"Previous in New in library").says.on);
    b.f.go_to(*now.in, now.stop, 1);
    CHECK(b.here().name == now.in->told(now.stop, 1).name && b.here().chosen == true);
}

TEST(words_said, "FB-UI-06: words that something went wrong, and what was done, are for a screen reader too") {
    reader b;
    CHECK(b.said().empty());
    b.segno.said = L"Added to the queue", b.segno.tell(change::notice), b.settle();
    CHECK(b.said() == std::vector<std::wstring>{L"Added to the queue"});
    b.segno.said.clear(), b.segno.tell(change::notice);
    b.segno.library = stand_in::mood::fails;
    b.f.open(section::artists), b.settle();
    CHECK(b.said() == std::vector<std::wstring>{L"Segno could not load your artists."});
    reader out({}, false);
    CHECK(out.said().empty());
    out.segno.refused = true;
    out.segno.state = connection::online, out.segno.tell(change::connection), out.settle();
    out.segno.state = connection::signed_out, out.segno.tell(change::connection), out.settle();
    CHECK(out.said().size() == 1 && out.said()[0].starts_with(L"This PC was signed out"));
}
TEST(said_again, "FB-UI-06: the same notice once more is new, and what was said already is not, whatever lay over it meanwhile") {
    reader b;
    const auto notice = [&] { b.segno.said = L"Added to the queue", b.segno.tell(change::notice), b.settle(); };
    b.segno.library = stand_in::mood::fails;
    b.segno.state = connection::no_answer, b.segno.tell(change::connection), b.settle();
    b.f.open(section::artists), b.settle();
    const auto state = b.told();
    CHECK((b.said() == std::vector<std::wstring>{L"Segno does not answer.", L"Segno could not load your artists."}));
    notice();
    const auto once = b.told();
    for (const auto& one : state) CHECK(std::ranges::find(once, one) != once.end()); // the state goes on under a notice
    for (const wchar_t* flyout : {L"DJ", L"Queues"}) {
        b.use(flyout);
        CHECK(b.f.parts().size() == 1 && b.told() == once);
        b.f.key({VK_ESCAPE});
    }
    b.f.show_now_playing(true), b.settle();
    CHECK(b.told() == once);
    b.f.show_now_playing(false);
    b.f.tools().ask({.title = L"Delete playlist", .button = L"Delete", .run = [](std::wstring, service::life, segno::told) {}}), b.settle();
    CHECK(b.f.parts().size() == 1 && b.told() == once);
    b.f.key({VK_ESCAPE});
    notice();
    CHECK(b.said().size() == 3 && b.told() != once);
}

TEST(told_signs, "Design guide §4, §11: the queue that is live says whether it plays and where, and Dislike has its short name") {
    reader b;
    b.use(L"Queues");
    CHECK(b.find(L"The Long Red Hour").says.name.ends_with(L" · Playing"));
    b.segno.press(service::button::pause);
    b.segno.now.elsewhere = L"Pixel 9", b.segno.tell(change::live), b.settle();
    CHECK(b.find(L"The Long Red Hour").says.name.ends_with(L" · Paused on Pixel 9"));
    b.f.key({VK_ESCAPE});
    b.segno.now.elsewhere.clear();
    b.segno.play_dj("liked"), b.settle();
    CHECK(b.has(L"Dislike") && b.find(L"Dislike").says.name == L"Dislike" && b.find(L"Skip album").says.name == L"Skip album");
}

TEST(told_ids, "FB-UI-06: what can become another one at its place says which one it is: covers, results, names, stars, the song's place, Undo, questions") {
    reader b;
    const auto id = [&](std::wstring_view name) { return b.find(name).says.id; };
    const auto ends = [&](std::wstring_view name, std::string_view with) { return (' ' + id(name)).ends_with(' ' + std::string(with)); };
    const album& red = album_named(b, "a-red");
    CHECK(ends(L"Seek", b.segno.now.now->song_id));
    CHECK(ends(b.segno.lists[0].name, b.segno.lists[0].id)); // on Home
    b.f.open(section::albums), b.settle();
    CHECK(ends(red.name, "a-red"));
    b.f.open(section::artists), b.settle();
    CHECK(ends(red.artist_name, red.by.front().artist_id));
    b.open<search_page>(red.name);
    CHECK(ends(red.name, "a-red"));
    b.open<album_view>(red);
    CHECK(ends(L"Album rating", "a-red") && ends(red.by.front().text, red.by.front().artist_id));

    CHECK(id(L"More ways to play") != id(L"Play on")); // what has no identity of its own has that of its button
    const std::string shuffle = id(L"Shuffle"), repeat = id(L"Repeat");
    b.segno.play_dj("liked"), b.settle();
    CHECK(ends(L"Dislike", "liked " + b.segno.now.now->album_id) && id(L"Dislike") != shuffle && id(L"Skip album") != repeat);

    b.segno.can_undo = service::dislike{"liked", "a-green"};
    b.segno.said = L"Skipped", b.segno.tell(change::notice), b.settle();
    CHECK(ends(L"Undo", "liked a-green"));

    const auto ask = [&] {
        b.f.tools().ask({.title = L"Delete playlist", .button = L"Delete", .run = [](std::wstring, service::life, told) {}}), b.settle();
        const std::string now = id(L"Delete");
        b.f.key({VK_ESCAPE});
        return now;
    };
    CHECK(ask() != ask());
    const auto open = [&] {
        b.use(L"Queues");
        const std::string now = id(L"Sunday walk");
        b.f.key({VK_ESCAPE});
        return now;
    };
    CHECK(open() != open());
}
TEST(menu_has_keyboard, "FB-UI-05, FB-UI-06: while a menu is open nothing in the panel has the keyboard, and afterwards the same as before") {
    frame_window w;
    SetFocus(w.window);
    w.f->open(section::albums), w.settle();
    for (int i = 0; i < 40 && !(w.f->with_keyboard() && w.f->with_keyboard()->menu_at({}).size()); ++i) w.key(VK_TAB);
    part* const before = w.f->with_keyboard();
    CHECK(before);
    bool nobody = false;
    PostMessageW(w.window, WM_CONTEXTMENU, 0, -1);
    PostMessageW(w.window, WM_NULL, 0, 0);
    PostMessageW(w.window, WM_KEYDOWN, VK_DOWN, 0);
    w.f->tools().box->post(before->alive(), [&] { nobody = !w.f->with_keyboard(); });
    PostMessageW(w.window, WM_KEYDOWN, VK_RETURN, 0); // the second entry: opened with the keyboard, it begins at the first
    w.settle();
    CHECK(nobody && w.f->with_keyboard() == before && w.segno.count("menu") == 0 && !w.segno.done.empty());
}
