#include "bench.h"
#include "look/measures.h"
#include "sheet.h"
#include "ui/now_playing.h"
#include "ui/queue_lines.h"

using namespace segno;

namespace {

struct list_c_bench : bench {
    list_c_bench(float w = 1400, float h = 890) : bench({}, true, w, h) {
        f.show_now_playing(true);
        settle();
    }
    now_playing& page() { return static_cast<now_playing&>(*f.parts()[0]); }
    queue_list& list() { return page().list(); }
    void go(float seconds) {
        for (float left = seconds; left > 0.001f; left -= 0.02f) {
            segno.pass(0.02);
            box->deliver();
            f.step({0.02f, false});
        }
    }
};

} // namespace

TEST(list_c_current_group, "FB-UI-03: Now Playing starts at the active album and restores earlier tracks when going back") {
    list_c_bench b;
    const auto& lines = b.list().rows().lines();
    // Default queue has 10 songs of album 0 (a-red) + 8 songs of album 1 (a-23) = 18 songs total.
    CHECK(lines.size() == 19);
    CHECK(lines[0].of == song_line::kind::song && lines[1].of == song_line::kind::song);
    CHECK(lines[10].of == song_line::kind::album && lines[11].of == song_line::kind::song);
    // The current album begins with a numbered row; selecting it picks only song 0.
    const rect r0 = b.list().rows().told(0, 0).at, r1 = b.list().rows().told(0, 1).at;
    CHECK(near_to(height(r0), measure::song_row) && near_to(height(r1), measure::song_row));
    CHECK(b.list().rows().rows_of(0).size() == 1 && b.list().rows().rows_of(0)[0].index == 0);
    b.segno.jump(12);
    b.settle();
    CHECK(lines.size() == 8 && lines.front().of == song_line::kind::song);
    CHECK(b.list().rows().rows_of(0).front().index == 10);
    CHECK(queue_lines(b.segno.now).size() == 20);
    b.segno.jump(9);
    b.settle();
    CHECK(lines.size() == 19 && lines.front().index == 0 && lines[10].of == song_line::kind::album);
}

TEST(list_c_album_keyboard_boundaries, "FB-UI-03, REQ-QUE-02: moving a headed album crosses the current headerless album without splitting it") {
    list_c_bench b;
    auto& list = b.list();
    list.focus(0);
    list.choose(0, 10);
    CHECK(list.key({.code = VK_UP, .alt = true}));
    b.settle();
    CHECK(b.segno.count("move 10 11 12 13 14 15 16 17 to 0") == 1);
    CHECK(list.rows().lines().size() == 10 && list.rows().lines().front().index == 8);
}

TEST(list_c_static_playing_mark, "FB-UI-03: Now Playing playback has no animation while its list rests, locally, paused or remote") {
    list_c_bench b;
    CHECK(b.list().step({0.02f, false}) == never);
    b.segno.press(service::button::pause);
    b.settle();
    CHECK(b.list().step({0.02f, false}) == never);
    b.segno.play_on("phone");
    b.settle();
    CHECK(b.list().step({0.02f, false}) == never);
}

TEST(list_c_bottom_fade_and_draw, "FB-UI-03: Now Playing draws cover rows, number rows, compilation artists and the 44 px bottom fade cleanly") {
    list_c_bench b(900, 608);
    song comp = *b.segno.now.entries[1].song;
    comp.artist_name = L"Other Artist";
    const song* orig = b.segno.now.entries[1].song;
    b.segno.now.entries[1].song = &comp;
    b.segno.tell(change::live);
    b.settle();
    sheet s(900, 608);
    b.p.use(s.dc.Get());
    s.draw([&] { b.f.draw(); });
    // Jump to the first numbered row and draw its static title marker.
    b.segno.jump(0);
    b.settle();
    s.draw([&] { b.f.draw(); });
    b.segno.now.entries[1].song = orig;
    // Empty queue draws no list rows.
    b.segno.empty();
    b.settle();
    CHECK(b.list().rows().lines().empty());
    s.draw([&] { b.f.draw(); });
    b.p.use(nullptr);
}
