#include "bench.h"
#include "look/cover_colours.h"
#include "sheet.h"
#include "ui/now_playing.h"
#include "ui/waveform.h"

using namespace segno;

namespace {

// Now Playing in a frame whose movements take their time. The queue is ten songs of one album, the fourth plays, and then eight of another.
struct song_bench : bench {
    song_bench() : bench({}, true, 1400, 890) {
        f.show_now_playing(true);
        settle();
        go(0.1f);
    }
    now_playing& page() { return static_cast<now_playing&>(*f.parts()[0]); }
    const song_change& way() { return page().way(); }
    void go(float seconds) {
        for (float left = seconds; left > 0.001f; left -= 0.02f) {
            segno.pass(0.02);
            box->deliver();
            f.step({0.02f, false});
        }
    }
    void jump(size_t row, double answers = 0.02) { // after so many seconds
        segno.jump(row);
        segno.delay = answers;
        go(0.04f);
        segno.delay = 0.02;
    }
    point cover() { return centre(page().told(1).at); }
    rect row(std::wstring_view name) {
        for (int i = 0; i < page().stops(); ++i)
            for (int k = 0; k < page().told(i).rows; ++k)
                if (const spoken s = page().told(i, k); s.name.starts_with(name)) return s.at;
        return {};
    }
};

} // namespace

TEST(song_side, "FB-UI-07: a new cover swings in from the side that the music goes to, and the old one steps back to the other") {
    song_bench b;
    CHECK(!b.way().moves());
    b.jump(12);
    b.go(0.1f);
    CHECK(b.way().moves() && b.way().coming().aside > 0 && b.way().coming().turn < 0 && b.way().leaving().turn > 0);
    CHECK(b.way().leaving().aside < 0 && b.way().leaving().scale < 1);
    b.go(2);
    CHECK(!b.way().moves() && b.way().coming().aside == 0 && b.way().coming().turn == 0 && b.way().coming().scale == 1 && b.way().leaving().strength == 0);
    b.jump(3);
    b.go(0.1f);
    CHECK(b.way().coming().aside < 0 && b.way().coming().turn > 0 && b.way().leaving().turn < 0);
}

TEST(song_circle_from, "FB-UI-07: the next look spreads from the cover's middle, and from the row for four seconds after a click started a song there") {
    song_bench b;
    b.jump(4);
    CHECK(b.way().circles().size() == 1 && b.way().circles()[0].from.x == b.cover().x && b.way().circles()[0].from.y == b.cover().y);
    const auto& one = b.way().circles()[0];
    CHECK(one.radius({0, 0, 1400, 890}) < 100);
    b.go(2);
    const std::wstring third = b.segno.now.entries[6].song->title;
    const point there = centre(b.row(third));
    CHECK(there.x > 0);
    const auto twice = [&] { b.f.press(there, false), b.f.release(there), b.f.press(there, true), b.f.release(there); };
    twice();
    b.go(0.04f);
    CHECK(b.segno.now.current == 6 && b.way().circles().size() == 1 && b.way().circles()[0].from.x == there.x && b.way().circles()[0].from.y == there.y);
    b.go(2);
    b.jump(7);
    CHECK(b.way().circles()[0].from.x == b.cover().x); // it counted once
    b.go(2);
    b.segno.done.clear();
    b.segno.now.entries[6].song_id = "another"; // the click is refused: the queue has changed meanwhile
    twice();
    b.go(4.2f);
    b.jump(8);
    CHECK(b.way().circles()[0].from.x == b.cover().x);
}

TEST(song_three, "FB-UI-07: three looks spread at once, a fourth finishes the oldest, and at the end the newest is left") {
    song_bench b;
    for (const size_t row : {4, 5, 6}) b.jump(row);
    CHECK(b.way().circles().size() == 3 && b.way().under().title.words() == b.segno.now.entries[3].song->title);
    b.jump(7);
    CHECK(b.way().circles().size() == 3 && b.way().under().title.words() == b.segno.now.entries[4].song->title);
    CHECK(b.way().circles()[0].t > b.way().circles()[1].t && b.way().circles()[1].t > b.way().circles()[2].t);
    b.go(1);
    CHECK(b.way().circles().empty() && b.way().under().title.words() == b.segno.now.entries[7].song->title);
}

TEST(song_same_cover, "FB-UI-07: a cover that stays the same stands still, only the new look passes over it") {
    song_bench b;
    b.jump(4);
    CHECK(b.way().circles().size() == 1 && b.way().coming().scale == 1 && b.way().coming().aside == 0 && b.way().leaving().strength == 0);
}

TEST(song_at_once, "FB-UI-07: with Windows' animations off, on another size and while Now Playing is closed the next song is there at once") {
    song_bench b;
    b.segno.jump(12);
    b.settle();
    CHECK(!b.way().moves() && b.way().under().title.words() == b.segno.now.entries[12].song->title && b.way().under().colours == b.page().colours());
    b.jump(3);
    CHECK(b.way().moves());
    b.f.resize(1200, 800);
    CHECK(!b.way().moves());
    auto& page = b.page();
    b.f.show_now_playing(false);
    b.go(3);
    b.jump(12);
    b.f.show_now_playing(true);
    b.go(0.04f);
    CHECK(!page.way().moves() && page.way().under().title.words() == b.segno.now.entries[12].song->title);
}

TEST(song_waits, "FB-UI-03, FB-UI-07: the last song's look stays until the next one's colours are there, but not for longer than a moment") {
    song_bench b;
    const paints old = b.page().colours();
    b.jump(12, 0.5);
    b.go(0.3f);
    CHECK(!b.way().moves() && b.way().under().title.words() == b.segno.now.entries[3].song->title);
    b.go(0.3f);
    CHECK(b.way().moves() && b.way().newest().title.words() == b.segno.now.entries[12].song->title && !(b.way().newest().colours == old));
    b.go(2);
    const paints light = b.page().colours();
    b.segno.start(5, 0, 0, true); // of a cover not seen before
    b.segno.tell(change::live);
    b.segno.delay = 3;
    b.go(0.04f);
    b.go(1.4f);
    CHECK(!b.way().moves());
    b.go(0.2f);
    CHECK(b.way().moves() && b.way().newest().colours == light); // it goes on without them
    b.go(1.2f);
    CHECK(!b.way().moves());
    b.go(0.4f);
    CHECK(b.way().circles().size() == 1 && b.way().newest().colours != light && b.way().circles()[0].from.x == b.cover().x && b.way().leaving().strength == 0);
}

TEST(song_ahead, "FB-UI-07: the next song's colours and waveform are asked for before it begins, once") {
    song_bench b;
    b.jump(9);
    b.go(1);
    const std::string next = b.segno.now.entries[10].song_id, cover = b.segno.now.entries[10].song->cover.id;
    CHECK(b.segno.count("waveform " + next) >= 1 && b.segno.count("windowColors " + cover) >= 1);
    b.segno.done.clear();
    b.jump(10, 1);
    CHECK(b.way().moves() && b.segno.count("waveform " + next) <= 1); // the player bar's own
    CHECK(b.segno.count("windowColors " + cover) == 0 && b.segno.count("cover " + cover + " " + std::to_string(cover_colours_side)) == 0);
}

TEST(song_ahead_failed, "FB-UI-03: when the next cover's colours could not be had ahead, they are asked for again as soon as its song plays") {
    song_bench b;
    const paints old = b.page().colours();
    b.segno.pictures = stand_in::mood::fails;
    b.jump(9); // the next one is of another album
    b.go(1);
    b.segno.pictures = stand_in::mood::answers;
    b.jump(10);
    b.go(2);
    const paints now = b.page().colours();
    CHECK(!(now == old) && !(now == now_playing_paints(standard_playing)));
}

TEST(song_waveform, "FB-UI-07: the waveform goes over to the next song's from left to right") {
    bench b;
    waveform w(b.f.tools(), waveform::look::on_the_floor);
    w.place({0, 0, 1400, 220});
    const auto go = [&](float seconds) { b.segno.pass(seconds), b.box->deliver(), w.step({seconds, false}); };
    for (int i = 0; i < 10; ++i) go(0.2f);
    const auto before = w.heights();
    CHECK(std::ranges::max(before) > 0.5f);
    b.segno.jump(4); // its values are there already
    go(0.02f);
    go(0.4f);
    const auto half = w.heights();
    go(1);
    const auto after = w.heights();
    const size_t last = after.size() - 1;
    float left = 0, right = 0, changed = 0;
    for (size_t i = 0; i <= last; ++i) {
        changed += std::abs(after[i] - before[i]);
        if (i < last / 10) left += std::abs(half[i] - after[i]);
        if (i > last - last / 20) right += std::abs(half[i] - before[i]);
    }
    CHECK(changed > 1 && left < 0.01f && right < 0.1f);
    b.segno.jump(5);
    w.step(at_once);
    b.segno.pass(0.1), b.box->deliver();
    w.step(at_once);
    const auto there = w.heights();
    go(1);
    CHECK(there == w.heights());
}

TEST(song_drawn, "FB-UI-07: within the circle the page has the next cover's ground, outside of it still the last one's, and the corner of a turning cover is clear") {
    song_bench b;
    sheet s(1400, 890);
    b.p.use(s.dc.Get());
    const auto draw = [&] { s.draw([&] { b.f.draw(); }); };
    draw();
    b.go(0.2f);
    draw();
    const point m = b.cover();
    const int x = static_cast<int>(m.x), up = 30;
    const int old = s.red(x, up), old_far = s.red(1390, 300);
    b.jump(12);
    b.go(0.36f);
    draw();
    const auto& one = b.way().circles().back();
    const float reach = one.radius(b.page().area());
    CHECK(reach > m.y && reach < 1390 - m.x);
    CHECK(std::abs(s.red(x, up) - old) > 5 && std::abs(s.red(1390, 300) - old_far) <= 1);
    b.go(2);
    draw();
    CHECK(std::abs(s.red(1390, 300) - old_far) > 5);
}

TEST(song_rated, "FB-UI-10: a rating that comes while the next song waits is only for the album whose stars are shown, also when nothing plays any more") {
    song_bench b;
    const auto stars = [&] {
        for (int i = 0; i < b.page().stops(); ++i)
            if (const spoken s = b.page().told(i); s.name == L"Album rating") return s;
        return spoken{};
    };
    const std::string shown = b.segno.now.now->album_id;
    const spoken before = stars();
    CHECK(!before.id.empty());
    const auto rated = [&](const std::string& album, int rating) { b.segno.rate(album, rating, 0), b.go(0.1f); };

    b.segno.start(5, 0, 0, true); // of a cover not seen before
    b.segno.tell(change::live);
    b.segno.delay = 1;
    b.go(0.04f);
    b.segno.delay = 0.02;
    CHECK(b.segno.now.now->album_id != shown);
    rated(b.segno.now.now->album_id, before.now > 2 ? 1 : 4);
    CHECK(stars().id == before.id && stars().now == before.now);

    b.segno.new_queue();
    b.segno.tell(change::live);
    b.box->deliver();
    CHECK(!b.segno.now.now);
    const int other = before.now > 2 ? 1 : 4;
    b.segno.rate(shown, other, 0);
    b.segno.pass(0.02), b.box->deliver();
    CHECK(stars().id == before.id && stars().now == other);
}
