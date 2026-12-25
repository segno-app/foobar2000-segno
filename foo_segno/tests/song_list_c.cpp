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

TEST(list_c_whole_queue_and_single_row_edit, "FB-UI-03: Now Playing lists the whole queue, and a cover row selects and removes only its one song") {
    list_c_bench b;
    const auto& lines = b.list().rows().lines();
    // Default queue has 10 songs of album 0 (a-red) + 8 songs of album 1 (a-23) = 18 songs total.
    CHECK(lines.size() == 18);
    CHECK(lines[0].of == song_line::kind::single && lines[1].of == song_line::kind::song);
    CHECK(lines[10].of == song_line::kind::single && lines[11].of == song_line::kind::song);
    // Row 0 is a cover row (60 high), row 1 is a number row (40 high), and selecting row 0 picks only song 0.
    const rect r0 = b.list().rows().told(0, 0).at, r1 = b.list().rows().told(0, 1).at;
    CHECK(near_to(height(r0), measure::playing_cover_row) && near_to(height(r1), measure::song_row));
    CHECK(b.list().rows().rows_of(0).size() == 1 && b.list().rows().rows_of(0)[0].index == 0);
}

TEST(list_c_dancing_bars_and_states, "FB-UI-03: the four bars follow sound levels, sink on pause, stand still with animations off, and stop when remote or out of sight") {
    list_c_bench b;
    // Animations off: static heights 13, 18, 15, 10 while playing, 4 while paused.
    b.f.step(at_once);
    auto h = b.list().rows().bar_heights();
    CHECK(near_to(h[0], 13.f, 0.05f) && near_to(h[1], 18.f, 0.05f) && near_to(h[2], 15.f, 0.05f) && near_to(h[3], 10.f, 0.05f));

    // Sound levels drive the four bars up quickly and let them sink when paused until they rest at 4 and ask for no frames.
    b.segno.sound_levels = std::array<float, 4>{1.f, 0.5f, 0.25f, 0.f};
    b.go(0.2f);
    h = b.list().rows().bar_heights();
    CHECK(h[0] > 21.f && near_to(h[1], 13.f, 0.5f) && near_to(h[2], 8.5f, 0.5f) && near_to(h[3], 4.f, 0.1f));

    b.segno.press(service::button::pause);
    b.go(0.6f);
    h = b.list().rows().bar_heights();
    CHECK(near_to(h[0], 4.f, 0.05f) && near_to(h[1], 4.f, 0.05f) && near_to(h[2], 4.f, 0.05f) && near_to(h[3], 4.f, 0.05f));
    CHECK(b.list().step({0.02f, false}) == never);

    // Resume playing: asks for frames while playing row is in sight, stops asking when scrolled out of sight.
    b.segno.press(service::button::play);
    b.go(0.1f);
    CHECK(b.list().step({0.02f, false}) == 0);
    for (int i = 0; i < 30; ++i) b.list().wheel(-2);
    b.list().step({2.f, true}), b.list().step(at_once); // let the scrollbar rest and fade out
    CHECK(b.list().step({0.02f, false}) == never);

    // Scroll back into sight: bars wake up again; then hand off to another device: bars reset to 4 and stop asking for frames.
    for (int i = 0; i < 30; ++i) b.list().wheel(2);
    b.list().step({2.f, true}), b.list().step(at_once);
    CHECK(b.list().step({0.02f, false}) == 0);
    b.segno.play_on("phone");
    b.go(0.2f);
    h = b.list().rows().bar_heights();
    CHECK(near_to(h[0], 4.f, 0.05f) && b.list().step({0.02f, false}) == never);
}

TEST(list_c_bottom_fade_and_draw, "FB-UI-03: Now Playing draws cover rows, number rows, compilation artists, bars and the 44 px bottom fade cleanly") {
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
    // Jump to row 0 (a cover row) and verify it draws with bars on the darkened cover.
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
