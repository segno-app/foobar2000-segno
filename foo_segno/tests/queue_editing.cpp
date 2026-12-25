#include "bench.h"
#include "choose.h"

#include <map>
#include <set>

using namespace segno;

namespace {

struct editing : queue_bench {
    static constexpr key_press del{VK_DELETE}, down{VK_DOWN, false, true}, up{VK_UP, false, true};
    // From one place to another, and let go there.
    void hold(point from, point to) { f.press(from, false), f.pointer(point{from.x + 9, from.y}), f.pointer(to), f.step(at_once); }
    void drag(point from, point to) { hold(from, to), f.release(to), settle(); }
    void choose(int row) { click(this->row(row)); }
    static point above(point p) { return {p.x, p.y - 8}; }
    static point below(point p) { return {p.x, p.y + 8}; }
    // The second album: its heading, and its songs.
    static point heading_2() { return {left, row(9).y + measure::queue_row / 2 + measure::queue_album_above + 20}; }
    static point row_2(int n) { return {left, row(n).y + measure::queue_album + measure::queue_album_above}; }
};

} // namespace

TEST(queue_remove_key, "REQ-QUE-02: Del removes what is selected, once for each press, and the keyboard goes to the row that is there now") {
    editing b;
    b.choose(2);
    CHECK(b.f.key(b.del));
    b.settle();
    CHECK(b.f.key({.code = VK_DELETE, .again = true}));
    b.settle();
    CHECK(b.segno.count("remove") == 1 && b.segno.count("remove 2") == 1);
    b.f.key({VK_RETURN});
    CHECK(b.segno.done.back() == "jump 2" && b.segno.now.now->song_id == "a-red-4");
}

TEST(queue_only_selected, "REQ-QUE-02: Del and Alt with the arrows act on all that is highlighted and on nothing else, wherever the keyboard is") {
    editing b;
    const auto toggle = [&](point at) { b.f.press(at, {false, true}), b.f.release(at); };
    b.choose(2);
    toggle(b.row(5)), toggle(b.row(5)); // now only the third is highlighted
    b.f.key(b.down);
    b.settle();
    CHECK(b.segno.count("move") == 1 && b.segno.count("move 2 to 3") == 1);
    b.f.key(b.del);
    b.settle();
    CHECK(b.segno.count("remove") == 1 && b.segno.count("remove 3") == 1);
    b.choose(4);
    b.f.key({VK_ESCAPE});
    CHECK(b.f.key(b.del) && b.f.key(b.up)); // and they do not go on to foobar2000
    b.settle();
    CHECK(b.segno.count("remove") == 1 && b.segno.count("move") == 1);
    b.click(b.row_2(12));
    toggle(b.heading()), toggle(b.heading()); // the keyboard is on an album that is not highlighted: the song moves by one
    b.f.key(b.up);
    b.settle();
    CHECK(b.segno.count("move") == 2 && b.segno.count("move 12 to 11") == 1);
    b.segno.play(service::album_id{"a-red"}, 0, 0);
    b.segno.append(service::album_id{"a-23"});
    b.settle();
    b.click(b.heading());
    toggle(b.row_2(12)); // an album and one more
    b.f.key(b.del);
    b.settle();
    CHECK(b.segno.count("remove 0 1 2 3 4 5 6 7 8 9 12") == 1);
}

TEST(queue_same_song, "REQ-QUE-02: when one of two entries with the same song is removed, the other one is not highlighted for it") {
    editing b;
    b.segno.play(service::song_ids{{"a-red-1", "a-23-1", "a-red-2", "a-23-2", "a-red-1"}}, 1, 0);
    b.settle();
    b.click({b.left, b.top + measure::queue_single / 2});
    b.f.key(b.del);
    b.settle();
    b.f.key(b.del);
    b.settle();
    CHECK(b.segno.count("remove 0") == 2 && b.segno.now.entries.size() == 3 && b.segno.now.entries[2].song_id == "a-red-1");
    b.f.key({VK_RETURN}); // the keyboard stayed at its place
    CHECK(b.segno.done.back() == "jump 0");
}

TEST(queue_remove_on, "REQ-QUE-02: Del again removes the next song or the next album, but not what is next after another device removed something") {
    editing b;
    b.choose(8);
    for (int i = 0; i < 3; ++i) b.f.key(b.del), b.settle();
    CHECK(b.segno.count("remove 8") == 3 && b.segno.now.entries.size() == 15); // the last two of one album and the first of the next
    b.click(b.heading());
    for (int i = 0; i < 2; ++i) b.f.key(b.del), b.settle();
    CHECK(b.segno.count("remove 0 1 2 3 4 5 6 7") == 1 && b.segno.count("remove 0 1 2 3 4 5 6") == 2 && b.segno.now.entries.empty());

    editing other;
    other.choose(2);
    other.segno.remove({2});
    other.settle();
    other.f.key(other.del), other.settle();
    CHECK(other.segno.count("remove") == 1);
    other.choose(2);
    other.f.key(other.del);
    other.segno.remove({5}); // at the same time
    other.settle();
    other.f.key(other.del), other.settle();
    CHECK(other.segno.count("remove") == 3);
}

TEST(queue_menu_late, "REQ-QUE-02: Play next in the queue's menu means the song that plays when it is chosen") {
    editing b;
    const std::string wanted = b.segno.now.entries[5].song_id;
    const menu m = b.at(b.row(5));
    b.segno.jump(1);
    b.settle();
    choose(m, L"Play next");
    b.settle();
    CHECK(b.segno.now.entries[2].song_id == wanted);
    b.segno.jump(5);
    b.settle();
    const menu own = b.at(b.row(7));
    b.segno.jump(7);
    b.settle();
    const int before = b.segno.count("move");
    choose(own, L"Play next"); // it plays itself by now
    CHECK(b.segno.count("move") == before);
}

TEST(queue_menu_of_another_queue, "REQ-QUE-03: what is chosen in the queue's menu after another queue has become the live one is not done to that one") {
    editing b;
    const auto entries = [&](const menu& m) {
        std::vector<std::wstring> all;
        for (const auto& i : m)
            if (i.words == L"Play" || i.words == L"Play next" || i.words == L"New queue from here" || i.words.starts_with(L"Remove")) all.push_back(i.words);
        return all;
    };
    const menu song = b.at(b.row(5)), album = b.at(b.heading());
    CHECK(entries(song).size() == 3 && entries(album).size() == 3);
    b.segno.now.queue_id = "another";
    for (const menu* m : {&song, &album})
        for (const auto& words : entries(*m)) {
            const auto before = b.segno.done.size();
            choose(*m, words);
            CHECK(b.segno.done.size() == before + 1 && b.segno.done.back() == "give up" && !b.segno.said.empty());
        }
}

TEST(queue_move_keys, "REQ-QUE-02: Alt with Up and Down moves a song by one, and again only once Segno's list has it there") {
    editing b;
    b.choose(2);
    b.f.key(b.down), b.f.key(b.down);
    CHECK(b.segno.count("move") == 1 && b.segno.count("move 2 to 3") == 1 && b.segno.count("refused") == 0);
    b.f.key({VK_RETURN}); // it still stands where it was, but there is another song now: nothing plays
    CHECK(b.segno.count("jump") == 0);
    b.settle();
    b.f.key(b.up);
    b.settle();
    CHECK(b.segno.count("move 3 to 2") == 1);
    b.choose(0);
    b.f.key(b.up);
    b.settle();
    CHECK(b.segno.count("move") == 2); // there is nothing above it
}

TEST(queue_move_album, "REQ-QUE-02: an album in the queue moves by a whole album") {
    editing b;
    b.click(b.heading());
    b.f.key(b.down);
    b.settle();
    CHECK(b.segno.count("move 0 1 2 3 4 5 6 7 8 9 to 8") == 1);
    b.f.key(b.up);
    b.settle();
    CHECK(b.segno.count("move 8 9 10 11 12 13 14 15 16 17 to 0") == 1);
}

TEST(queue_drag_rows, "REQ-QUE-02, design guide §3: songs land above or below the row under the mouse, and nowhere else") {
    editing b;
    b.drag(b.row(2), b.above(b.row(6)));
    CHECK(b.segno.count("move 2 to 5") == 1);
    b.drag(b.row(6), b.below(b.row(1)));
    CHECK(b.segno.count("move 6 to 2") == 1);
    b.segno.done.clear();
    b.drag(b.row(2), b.below(b.row(2)));
    b.drag(b.row(2), b.above(b.row(3)));
    b.drag(b.row(2), {600, 400});
    CHECK(b.segno.count("move") == 0);
    b.drag(b.heading(), b.below(b.row_2(17)));
    CHECK(b.segno.count("move 0 1 2 3 4 5 6 7 8 9 to 8") == 1);
}

TEST(queue_gap, "Design guide §3: the line stands where the music lands, above the headings of the song that it comes before") {
    bench b;
    song_list list(b.f.tools(), {.row = 34, .title = type::body, .title_now = type::body, .fine = type::minor, .number = 20, .length = 44}, {});
    list.show({{.of = song_line::kind::album, .index = 0}, {.index = 0}, {.of = song_line::kind::album, .index = 1}, {.of = song_line::kind::disc, .index = 1}, {.index = 1}});
    list.lay(0, 0, 300);
    std::map<size_t, std::set<float>> lines; // for each place in the queue
    for (float y = 0; y < height(list.area()); y += 2)
        if (const auto gap = list.gap_at(y)) lines[gap->before].insert(gap->line);
    CHECK(lines.size() == 3 && lines[0].size() == 1 && lines[1].size() == 1 && lines[2].size() == 1);
    CHECK(*lines[0].begin() < 34 && *lines[1].begin() < *lines[2].begin() - 3 * 34 && *lines[2].begin() == height(list.area()));
}

TEST(queue_drag_several, "REQ-QUE-02: all that is selected moves together, and a mere click selects the one row") {
    editing b;
    b.choose(2);
    b.f.press(b.row(5), {false, true}), b.f.release(b.row(5));
    b.drag(b.row(5), b.above(b.row(8)));
    CHECK(b.segno.count("move 2 5 to 6") == 1);
    b.choose(6);
    b.f.key(b.del);
    CHECK(b.segno.count("remove 6") == 1 && b.segno.count("remove 6 7") == 0);
}

TEST(queue_drag_ends, "Design guide §3: Esc and a lost mouse end a drag without a change, and a page may close meanwhile") {
    editing b;
    b.hold(b.row(2), b.row(6));
    CHECK(b.f.carries() && b.f.key({VK_ESCAPE}) && !b.f.carries());
    b.f.release(b.row(6));
    b.hold(b.row(2), b.row(6));
    b.f.cancel_press();
    b.f.release(b.row(6));
    b.hold(b.row(2), b.row(6));
    b.f.show_now_playing(true);
    CHECK(!b.f.carries());
    b.f.release(b.row(6));
    CHECK(b.segno.count("move") == 0);
}

TEST(queue_drag_late, "REQ-QUE-02: songs that are carried while another list comes do not move in it") {
    editing b;
    b.hold(b.row(2), b.row(6));
    b.segno.play(service::album_id{"a-06"}, 0, 0);
    b.settle();
    b.f.release(b.row(6));
    CHECK(b.segno.count("move") == 0);
}

TEST(queue_drag_scrolls, "Design guide §3: the list goes on at its ends while something is carried there") {
    editing b;
    b.f.resize(1400, 500);
    b.f.step(at_once);
    b.hold(b.row(2), {b.left, 425});
    for (int i = 0; i < 200; ++i) b.pass(0.02f);
    b.f.release({b.left, 425});
    CHECK(b.segno.count("move 2 to 17") == 1);
}

TEST(drop_music, "REQ-QUE-02: albums, artists, playlists and songs from the pages land where the line stands") {
    editing b;
    b.f.open(section::albums);
    b.settle();
    const point tile{100, 200};
    b.f.press(tile, false), b.f.pointer(point{102, 201}), b.f.release(tile);
    CHECK(b.segno.count("album a-18") == 1); // that was a click
    b.settle();
    b.drag({100, 200}, b.above(b.row(1))); // the cover on its page
    CHECK(b.segno.count("insert a-18 1") == 1);
    b.f.go(-1);
    b.settle();
    const auto afresh = [&] { b.segno.play(service::album_id{"a-red"}, 0, 0), b.settle(); };
    afresh();
    b.drag(tile, b.above(b.heading()));
    CHECK(b.segno.count("insert a-18 0") == 1 && b.segno.count("album a-18") == 1);
    b.f.open(section::artists);
    afresh();
    b.drag(tile, b.above(b.heading()));
    CHECK(b.segno.count("insert " + b.segno.all.front().by.front().artist_id + " 0") == 1);
    afresh();
    b.drag({60, 860}, b.above(b.heading())); // the player bar's
    CHECK(b.segno.count("insert a-red 0") == 1 && !b.f.carries());
}

TEST(drop_songs, "REQ-QUE-02: selected songs of an album land in its order, whichever was selected first") {
    editing b;
    b.f.open(section::albums);
    b.settle();
    b.click({100, 200});
    b.settle();
    // From its foot upwards, the first row that is there: the last song.
    float y = 830;
    for (std::optional<point> at; y > 100; y -= 4) {
        at = point{700, y};
        if (!b.f.menu_at(at).empty()) break;
    }
    y -= 12;
    b.click({700, y});
    b.f.press({700, y - measure::song_row}, {false, true}), b.f.release({700, y - measure::song_row});
    b.drag({700, y}, b.above(b.row(1)));
    CHECK(b.segno.count("insert a-18-7 a-18-8 1") == 1);
}

TEST(drop_late, "REQ-QUE-02: music that is let go after the songs beside the line have changed is not added") {
    editing b;
    b.hold({60, 860}, b.above(b.row(3)));
    b.segno.now.entries[3].song_id = "another"; // which the list does not show yet
    b.f.pointer(b.above(b.row(3)));
    b.f.release(b.above(b.row(3)));
    CHECK(b.segno.count("insert") == 0);
}

TEST(drop_first, "Design guide §3: the empty queue takes music anywhere in it, and nothing starts by that") {
    editing b;
    b.f.open(section::albums);
    b.segno.empty();
    b.settle();
    b.drag({100, 200}, {b.left, 600});
    CHECK(b.segno.count("append a-18") == 1 && b.segno.count("play") == 0 && b.segno.now.state == live::state::paused);
}

TEST(drop_in_now_playing, "REQ-QUE-02, REQ-QUE-08: the list in Now Playing takes and moves songs as the one beside the page") {
    editing b;
    b.f.show_now_playing(true);
    b.settle();
    float y = 100; // of the first song
    for (std::optional<point> at; y < 800; y += 4) {
        at = point{1000, y};
        const menu made = b.f.menu_at(at);
        if (!made.empty() && made.back().words.starts_with(L"Remove")) break;
    }
    b.drag({1000, y + 20}, {1000, y + measure::playing_cover_row + measure::song_row + measure::song_row / 2 + 8});
    CHECK(b.segno.count("move 0 to 2") == 1);
    b.drag({300, 300}, {1000, y + 4}); // its cover
    CHECK(b.segno.count("insert a-red 0") == 1);
}
