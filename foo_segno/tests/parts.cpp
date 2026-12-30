#include "bench.h"
#include "look/measures.h"
#include "sheet.h"
#include "ui/facts.h"
#include "ui/links.h"
#include "ui/player_bar.h"
#include "ui/queue_lines.h"
#include "ui/stars.h"
#include "ui/tiles.h"
#include "ui/waveform.h"

using namespace segno;

namespace {

void click(part& p, point at) { p.press(at, false), p.release(at); }

bool same(const rect& a, const rect& b) { return near_to(a.left, b.left) && near_to(a.top, b.top) && near_to(a.right, b.right) && near_to(a.bottom, b.bottom); }

std::vector<tile> covers_of(int n) {
    std::vector<tile> all;
    for (int i = 0; i < n; ++i) all.push_back({.cover = {"17." + std::to_string(i)}, .name = L"Album", .album_id = "x" + std::to_string(i)});
    return all;
}

// Tiles that remember what was opened and played.
struct shown_tiles {
    bench b;
    int opened = -1, played = -1;
    tiles t;
    explicit shown_tiles(tiles::look l)
        : t(b.f.tools(), l, {.open = [this](size_t i) { opened = static_cast<int>(i); }, .play = [this](size_t i) { played = static_cast<int>(i); }}) {}
    int chosen() { return t.key({VK_RETURN}) ? opened : -1; }
    void rest_on(point at) { t.hover(at), t.step({measure::hover_rest + 0.01f}), t.step(at_once); }
};

} // namespace

// ---- Covers in rows ---------------------------------------------------------------------------------------------------

TEST(tiles_fill, "REQ-BRW-02: at every width the last cover of a row ends at the right edge, and none is larger than its most") {
    shown_tiles s({.gap = 24, .most = 160});
    s.t.show(covers_of(400));
    for (float w = 300; w < 3800; w += 37) {
        s.t.lay(32, 0, w);
        const float columns = (w + 24) / (s.t.side() + 24);
        CHECK(s.t.side() <= 160 && s.t.side() > 60 && near_to(columns, std::round(columns)));
    }
}

TEST(tiles_find, "FB-Q-02: among 3,000 covers under headings the one under the mouse is found, and between them none") {
    shown_tiles s({.gap = 20, .most = 100}); // ten in a row of 1180
    s.t.show(covers_of(3000), {{0, L"A"}, {15, L"B"}});
    const float high = s.t.lay(0, 0, 1180), first = measure::heading_line + measure::heading_gap;
    const float second = first + 220 + measure::shelf_gap + first;
    click(s.t, {50, first + 50});
    CHECK(s.opened == 0);
    click(s.t, {410, first + 130});
    CHECK(s.opened == 13);
    s.opened = -1;
    click(s.t, {890, first + 130}); // the row ends before it
    click(s.t, {110, first + 50});  // between two
    click(s.t, {50, 10});           // the heading
    CHECK(s.opened == -1);
    click(s.t, {50, second + 50});
    CHECK(s.opened == 15);
    click(s.t, {530, high - 50});
    CHECK(s.opened == 2999);
}

TEST(tiles_keys, "FB-UI-06: the arrow keys go from cover to cover, over headings too, and stay in the list") {
    shown_tiles s({.gap = 20, .most = 100});
    s.t.show(covers_of(40), {{0, L"A"}, {15, L"B"}});
    s.t.lay(0, 0, 1180);
    s.t.focus(0);
    CHECK(s.t.stops() == 1 && s.chosen() == 0);
    s.t.key({VK_LEFT});
    CHECK(s.chosen() == 0);
    for (int i = 0; i < 7; ++i) s.t.key({VK_RIGHT});
    s.t.key({VK_DOWN}); // the row below is shorter: its last one
    CHECK(s.chosen() == 14);
    s.t.key({VK_DOWN});
    CHECK(s.chosen() == 19);
    s.t.key({VK_UP});
    CHECK(s.chosen() == 14);
    s.t.key({VK_END});
    CHECK(s.chosen() == 39 && !s.t.key({VK_DOWN})); // the page scrolls
}

TEST(tiles_names, "Design guide §4: the name of a cover comes with the keyboard and goes with it") {
    bench b;
    int named = -2;
    tiles t(b.f.tools(), {.gap = 20, .most = 100}, {.pointed = [&](int i) { named = i; }});
    t.show(covers_of(3));
    t.lay(0, 0, 1180);
    t.focus(0);
    CHECK(named == 0);
    t.key({VK_RIGHT});
    CHECK(named == 1);
    t.focus(-1);
    CHECK(named == -1);
}

TEST(tiles_play, "Design guide §4: Play is on a cover when the mouse has rested there, and not on the album that plays") {
    shown_tiles s({.gap = 20, .most = 100});
    auto all = covers_of(3);
    all[1].album_id = "a-red"; // plays
    s.t.show(std::move(all));
    s.t.lay(0, 0, 1180);
    click(s.t, {16, 84});
    CHECK(s.opened == 0 && s.played == -1); // too soon
    s.rest_on({16, 84});
    click(s.t, {16, 84});
    CHECK(s.played == 0);
    s.rest_on({136, 84});
    click(s.t, {136, 84});
    CHECK(s.opened == 1 && s.played == 0);
}

TEST(tiles_pages, "A shelf turns by whole pages and keeps its place when the width changes") {
    shown_tiles s({.gap = 20, .most = 100, .rows = 2});
    s.t.show(covers_of(50));
    s.t.lay(0, 0, 1180);
    CHECK(!s.t.can_turn(-1) && s.t.can_turn(1));
    s.t.turn(1), s.t.turn(1);
    CHECK(s.t.first() == 40 && !s.t.can_turn(1));
    s.t.turn(1);
    CHECK(s.t.first() == 40);
    s.t.lay(0, 0, 580); // five in a row
    CHECK(s.t.first() == 40 && s.t.can_turn(-1));
}

TEST(tiles_in_sight, "FB-Q-02: of 3,000 covers only those in sight are asked for, and those that scrolled away are not waited for") {
    shown_tiles s({.gap = 20, .most = 100});
    sheet paper(1180, 600);
    s.b.p.use(paper.dc.Get());
    s.b.settle();
    s.t.show(covers_of(3000));
    s.t.lay(0, 0, 1180);
    s.b.segno.delay = 10;
    scroller list;
    list.place({0, 0, 1180, 600}, height(s.t.area()));
    auto& covers = s.b.f.tools().covers;
    const paints c = neutral_paints(false);
    const auto picture = [&] {
        paper.draw([&] {
            s.b.p.stand_on(c.ground);
            list.begin(s.b.p);
            {
                const painter::moved up(s.b.p, 1, 0, -list.y());
                s.t.draw(s.b.p, c);
            }
            list.end(s.b.p, c);
        });
        covers.drawn();
    };
    picture();
    CHECK(s.b.segno.count("cover 17.") == 50);
    list.go(20000);
    list.step(at_once);
    picture();
    picture();
    CHECK(s.b.segno.count("cover 17.") > 90 && s.b.segno.count("cover 17.") <= 110);
    s.b.pass(11);
    CHECK(!covers.find({"17.0"}, 100).bits);
    list.go(0);
    list.step(at_once);
    picture(); // now they are asked for again
    s.b.pass(11);
    CHECK(covers.find({"17.0"}, 100).bits);
}

TEST(pictures_fail, "A cover that could not be had is asked for once, and again when Segno is back") {
    bench b;
    sheet paper(10, 10);
    b.p.use(paper.dc.Get());
    b.segno.pictures = stand_in::mood::fails;
    auto& covers = b.f.tools().covers;
    const auto ask = [&] { covers.find({"17.7"}, 100), covers.drawn(), b.settle(); };
    ask(), ask(), ask();
    CHECK(b.segno.count("cover 17.7") == 1);
    b.segno.pictures = stand_in::mood::answers;
    b.segno.tell(change::connection);
    b.settle();
    ask();
    CHECK(b.segno.count("cover 17.7") == 2 && covers.find({"17.7"}, 100).bits);
}

// ---- What belongs to the playing song ---------------------------------------------------------------------------------

TEST(waveform_parts, "FB-UI-03: fewer bars than values show the highest of each part, more bars show each value for longer") {
    const std::vector<float> values{0.1f, 0.9f, 0.2f, 0.3f};
    CHECK((waveform::in_parts(values, 2) == std::vector{0.9f, 0.3f}));
    CHECK((waveform::in_parts(values, 8) == std::vector{0.1f, 0.1f, 0.9f, 0.9f, 0.2f, 0.2f, 0.3f, 0.3f}));
    CHECK((waveform::in_parts({}, 2) == std::vector{0.f, 0.f}));
}

TEST(waveform_seeks, "FB-UI-03: a click or a drag in the waveform goes there once it is let go, and not when the drag is taken away") {
    bench b;
    waveform w(b.f.tools(), waveform::look::in_the_bar);
    w.place({100, 0, 300, 32}); // the song has 292 seconds
    w.press({150, 10}, false);
    w.drag({200, 90});
    CHECK(w.shown_place() == 146000 && b.segno.count("seek") == 0);
    w.release({200, 90});
    CHECK(b.segno.count("seek 146000") == 1);
    w.press({120, 10}, false);
    w.cancel();
    w.release({120, 10});
    w.press({250, 10}, false);
    w.release({900, 10}); // past the end
    CHECK(b.segno.count("seek") == 2 && b.segno.count("seek 292000") == 1);
    b.segno.now.now.reset();
    CHECK(!w.press({150, 10}, false) && w.stops() == 0);
}

TEST(waveform_once, "FB-UI-03: the values of a song are asked for once, and again for the next song") {
    bench b;
    b.segno.done.clear();
    waveform w(b.f.tools(), waveform::look::in_the_bar);
    w.step(at_once), w.step(at_once);
    CHECK(b.segno.count("waveform a-red-4") == 1);
    b.segno.jump(4);
    w.step(at_once);
    CHECK(b.segno.count("waveform") == 2);
}

TEST(waveform_again, "FB-UI-03: values that Segno gave no answer for are asked for again once it is back, however late that comes out, and not without end") {
    bench b;
    b.segno.waveforms = stand_in::mood::fails;
    waveform w(b.f.tools(), waveform::look::in_the_bar);
    w.place({100, 0, 300, 32});
    const auto pass = [&] { b.settle(), w.step(at_once); };
    const auto back = [&] {
        b.segno.state = connection::online;
        w.changed(change::connection);
    };
    b.segno.done.clear();
    w.step(at_once), pass(), pass();
    CHECK(b.segno.count("waveform a-red-4") == 1);
    b.segno.state = connection::reconnecting;
    w.changed(change::connection), pass();
    CHECK(b.segno.count("waveform a-red-4") == 1);
    w.press({150, 10}, false);
    back(), w.step(at_once);
    CHECK(b.segno.count("waveform a-red-4") == 2 && w.shown_place() == 73000); // the drag goes on
    back(); // before the answer
    pass(), pass();
    CHECK(b.segno.count("waveform a-red-4") == 3);
    b.segno.waveforms = stand_in::mood::gone; // it has none
    back(), pass(), back(), pass();
    CHECK(b.segno.count("waveform a-red-4") == 4);
}

TEST(waveforms_again_in_frame, "FB-UI-03: the player bar and Now Playing, and its colours, take up what was missing once Segno is back") {
    bench b;
    b.segno.waveforms = b.segno.pictures = stand_in::mood::fails;
    b.segno.jump(4);
    b.segno.start(1, 0, 0, true); // another cover
    b.settle();
    b.f.show_now_playing(true);
    b.settle();
    const auto ground = b.f.caption().ground;
    b.segno.waveforms = b.segno.pictures = stand_in::mood::answers;
    b.segno.done.clear();
    b.segno.tell(change::connection);
    b.settle();
    CHECK(b.segno.count("waveform") == 1 && b.f.caption().ground != ground);
    b.f.show_now_playing(false);
    b.settle();
    CHECK(b.segno.count("waveform") == 2);
    b.segno.tell(change::connection);
    b.settle();
    CHECK(b.segno.count("waveform") == 2);
}

struct tile_bench : bench {
    int opened = 0;
    player_bar bar{f.tools(), [this] { ++opened; }, [](const rect&) {}};
    rect at(float wide) { return bar.place({0, 836, wide, 900}), bar.told(0).at; }
    void title(std::wstring words) { segno.now.now->title = std::move(words), bar.changed(change::live); }
};

TEST(player_tile, "FB-UI-03: the playing song stands on a tile as wide as its words, which never reaches the buttons and opens Now Playing") {
    tile_bench b;
    b.title(L"Rain");
    const auto& now = *b.segno.now.now;
    const float words = std::ceil(b.p.text_width(type::minor, now.artist + L" · " + now.album));
    CHECK(words > b.p.text_width(type::strong, L"Rain") && same(b.at(1400), {26, 842, 84 + words + 20, 894}));
    b.title(std::wstring(80, L'W'));
    const rect at_once_wide = b.bar.told(0).at; // not only with the next change of size
    CHECK(same(at_once_wide, b.at(1400)));
    CHECK(b.at(1800).right == 426 && b.at(900).right == 226);
    for (const float wide : {900.f, 1299.f, 1300.f, 1400.f, 1600.f, 1800.f}) {
        const float right = b.at(wide).right; // told by the bar itself, before its next button
        CHECK(right + 8 <= b.bar.told(1).at.left && right > 200);
    }
    CHECK(b.at(1300).right == 306 && b.at(1540).right == 426); // the waveform gives way first
    const auto play = [&] { return b.at(1400), b.bar.told(3).at.left; };
    const float with_long_words = play();
    b.title(L"Rain");
    CHECK(play() == with_long_words);
    click(b.bar, {150, 868});
    CHECK(b.opened == 1);
    // A lost device takes the second line, with the place only where there is room (REQ-CON-09).
    b.segno.now.lost = live::lost_device{L"Pixel 9", device_kind::phone};
    b.bar.changed(change::live);
    const float short_news = std::ceil(b.p.text_width(type::minor, news_of_device(b.segno.live(), b.segno.place(), true)));
    const float long_news = std::ceil(b.p.text_width(type::minor, news_of_device(b.segno.live(), b.segno.place())));
    CHECK(b.at(900).right == 84 + short_news + measure::tile_end_narrow && b.at(1400).right == 84 + long_news + measure::tile_end && long_news > short_news);
    b.segno.empty();
    b.bar.changed(change::live);
    CHECK(same(b.at(1400), {32, 848, 72, 888})); // only a plate
}

TEST(player_tile_paints, "FB-UI-03: the tile has the playing cover's colours on every page, and under the pointer only its cover is darker") {
    tile_bench b;
    b.title(std::wstring(40, L'i'));
    const rect r = b.at(1400);
    sheet s(1400, 900);
    b.p.use(s.dc.Get());
    paints c = page_paints({colour::from_rgb(0, 0, 255), colour::from_rgb(255, 255, 255), colour::from_rgb(0, 255, 255)});
    put_tile(c, cover_palette{colour::from_rgb(200, 0, 0), colour::from_rgb(255, 255, 255), colour::from_rgb(0, 255, 0)});
    const auto draw = [&] { s.draw([&] { b.bar.draw(b.p, c); }); };
    for (int i = 0; i < 3; ++i) draw(), b.settle(); // its cover comes
    const int inside_x = static_cast<int>(r.right) - 6, y = 868;
    CHECK(s.red(inside_x, y) == 200 && s.red(static_cast<int>(r.right) + 3, y) == 0);
    CHECK(s.green(static_cast<int>(r.right) - 1, y) > 10); // its hairline
    const int cover = s.red(52, 852);
    b.bar.hover(point{150, 868});
    b.bar.step(at_once);
    draw();
    CHECK(s.red(inside_x, y) == 200 && s.red(52, 852) < cover * 2 / 3 && cover > 60);
    b.segno.empty();
    b.bar.changed(change::live);
    draw();
    CHECK(s.red(76, 868) == 0 && s.green(600, 868) == 0); // neither tile nor waveform
}

TEST(time_goes_on, "FB-Q-01: the time beside the waveform needs a frame each second, and none while the song is paused") {
    live l;
    l.state = live::state::playing;
    l.now = live::playing{.duration = 10000};
    CHECK(near_to(until_next_second(l, 1200), 0.8f, 0.02f));
    l.state = live::state::paused;
    CHECK(until_next_second(l, 1200) == never);
}

TEST(stars_rate, "REQ-QUE-09: a click gives a star, a click on the rating takes it away, the arrow keys change it by one") {
    bench b;
    stars s(b.f.tools());
    s.place(at(0, 0, stars::wide(), 24));
    CHECK(s.stops() == 0 && !s.press({5, 10}, false)); // no album yet
    s.show("a-green", 4);
    const auto star = [](int n) { return point{(static_cast<float>(n) - 0.5f) * (measure::star + measure::star_gap), 10}; };
    click(s, star(2));
    click(s, star(2));
    s.key({VK_RIGHT});
    s.key({VK_LEFT});
    s.key({VK_LEFT}); // is none already
    CHECK(b.segno.count("rate") == 4);
    for (const char* one : {"rate a-green 2 4", "rate a-green 0 2", "rate a-green 1 0", "rate a-green 0 1"}) CHECK(b.segno.count(one) == 1);
}

TEST(press_of_another, "REQ-QUE-09, FB-UI-03: what was pressed before the song changed does nothing to the next one") {
    bench b;
    stars s(b.f.tools());
    s.place(at(0, 0, stars::wide(), 24));
    s.show("a-green", 4);
    s.press({5, 10}, false);
    s.show("a-red", 0);
    s.release({5, 10});
    CHECK(b.segno.count("rate") == 0);
    waveform w(b.f.tools(), waveform::look::in_the_bar);
    w.place({100, 0, 300, 32});
    w.press({150, 10}, false);
    b.segno.jump(5);
    w.release({150, 10});
    CHECK(b.segno.count("seek") == 0);
}

TEST(double_click_on_one, "REQ-P-05: a double click plays only when both clicks were on the same song") {
    bench b;
    int played = 0;
    song_list l(b.f.tools(), {.row = 40}, {.play = [&](const song_line&) { ++played; }});
    const auto show = [&](const wchar_t* title) { l.show({{.title = title}}), l.lay(0, 0, 300); };
    show(L"One");
    l.press({50, 10}, false);
    show(L"Two");
    l.press({50, 10}, true);
    CHECK(played == 0);
    l.press({50, 10}, false);
    l.press({50, 10}, true);
    CHECK(played == 1);
}

TEST(row_ring, "Design guide §10: a row has the focus ring when the keyboard chose it, not after a click") {
    bench b;
    sheet s(300, 80);
    b.p.use(s.dc.Get());
    const paints c = neutral_paints(false);
    song_list l(b.f.tools(), {40, type::row, type::row_strong, type::facts, 32, 56}, {});
    l.show({{.title = L"One"}, {.title = L"Two"}});
    l.lay(0, 0, 300);
    l.show_ring(true);
    const auto top_edge = [&] {
        int most = 0;
        s.draw([&] { l.draw(b.p, c); });
        for (int y = 0; y < 5; ++y) most = std::max(most, s.green(150, y));
        return most;
    };
    l.press({150, 20}, false);
    const int clicked = top_edge();
    l.key({VK_DOWN}), l.key({VK_UP});
    CHECK(top_edge() > clicked + 50);
    l.press({150, 20}, false);
    CHECK(top_edge() == clicked);
}

TEST(links_fewer, "FB-UI-06: when there are fewer links than before the last one has the keyboard, and without any none has") {
    bench b;
    std::string opened;
    links l(b.f.tools(), type::body, [&](const credit_part& to) { opened = to.artist_id; });
    l.show({{L"One", "1"}, {L" & ", ""}, {L"Two", "2"}});
    l.focus(1);
    l.show({{L"Three", "3"}});
    CHECK(l.focused() == 0 && l.key({VK_RETURN}) && opened == "3");
    l.show({});
    CHECK(l.focused() == -1);
}

// ---- The queue --------------------------------------------------------------------------------------------------------

static live queue_of(std::initializer_list<const char*> albums, int current, std::vector<song>& songs) {
    live l;
    songs.clear();
    for (const char* id : albums) {
        song s;
        s.id = "s" + std::to_string(songs.size());
        s.album_id = id;
        s.album_name = std::wstring(1, static_cast<wchar_t>(*id));
        s.track = static_cast<int>(songs.size()) + 1;
        s.duration = 60000;
        songs.push_back(std::move(s));
    }
    for (const auto& s : songs) l.entries.push_back({s.id, s.album_id, &s});
    l.current = current;
    return l;
}

TEST(queue_blocks, "REQ-QUE-02: three songs of an album in a row stand under its heading, others alone, and each line knows its place") {
    using kind = song_line::kind;
    std::vector<song> songs;
    const auto lines = queue_lines(queue_of({"a", "a", "a", "b", "b", "c", "a"}, 0, songs));
    std::vector<kind> kinds;
    for (const auto& line : lines) kinds.push_back(line.of);
    CHECK((kinds == std::vector{kind::album, kind::song, kind::song, kind::song, kind::single, kind::single, kind::single, kind::single}));
    CHECK(lines[0].title == L"a" && lines[0].line == L"3m" && lines[0].index == 0 && lines[7].index == 6);
}

TEST(queue_heading, "REQ-QUE-02: a heading has what any of its songs knows, the artist in the place of an unknown album, or is left out") {
    std::vector<song> songs;
    auto l = queue_of({"a", "a", "a"}, 0, songs);
    l.entries[0].song = nullptr; // not known yet
    CHECK(queue_lines(l).front().title == L"a" && queue_lines(l).front().line == L"2m");
    for (auto& s : songs) s.album_name.clear(), s.artist_name = L"Tessel";
    CHECK(queue_lines(l).front().title == L"Tessel" && queue_lines(l).front().line == L"2m");
    for (auto& s : songs) s.artist_name.clear();
    CHECK(queue_lines(l).size() == 3 && queue_lines(l).front().of == song_line::kind::song);
}

TEST(queue_playing_lines, "FB-UI-03: Now Playing numbers its current album block, keeps pairs as singles and adds headings for other blocks") {
    using kind = song_line::kind;
    std::vector<song> songs;
    auto l = queue_of({"a", "a", "a", "b", "b", "c", "a"}, 1, songs);
    songs[0].artist_name = L"First";
    songs[1].artist_name = L"First";
    songs[2].artist_name = L"Guest"; // compilation difference
    songs[3].artist_name = L"Second";
    songs[4].artist_name = L"Second";
    songs[5].artist_name = L"Solo";
    songs[5].album_id.clear(), songs[5].album_name.clear();
    l.entries[5].album_id.clear();
    const auto lines = playing_lines(l);
    std::vector<kind> kinds;
    for (const auto& line : lines) kinds.push_back(line.of);
    CHECK((kinds == std::vector{kind::song, kind::song, kind::song, kind::single, kind::single, kind::single, kind::single}));
    CHECK(lines[0].line.empty() && lines[1].line.empty() && lines[2].line == L"Guest");
    CHECK(lines[5].line == L"Solo" && lines[6].of == kind::single && lines[6].index == 6);
    l.current = 4;
    const auto changed = playing_lines(l);
    CHECK(changed.size() == 4 && changed[0].index == 3 && changed[1].index == 4);
    CHECK(changed.front().of == kind::single && changed.back().index == 6);
    l.current = 6;
    CHECK(playing_lines(l).front().index == 3); // pairs and singles form one group
    l.current = -1;
    CHECK(playing_lines(l)[0].of == kind::album);
    CHECK(playing_lines(live{}).empty());
}

TEST(playing_context_changes, "FB-UI-03: Now Playing groups contiguous runs only and changes presentation as the playing song moves") {
    using kind = song_line::kind;
    std::vector<song> songs;
    auto l = queue_of({"a", "a", "a", "b", "a", "a", "a", "", "", ""}, 1, songs);
    auto lines = playing_lines(l);
    CHECK(lines.size() == 11 && lines[0].of == kind::song && lines[4].of == kind::album);
    CHECK(lines[8].of == kind::single && lines[9].of == kind::single && lines[10].of == kind::single);
    l.current = 5;
    lines = playing_lines(l);
    CHECK(lines.size() == 6 && lines[0].of == kind::song && lines[0].index == 4);
    for (const auto& line : lines)
        if (line.is_song()) CHECK(line.song_id == l.entries[line.index].song_id);
    l.entries.erase(l.entries.begin() + 6);
    lines = playing_lines(l);
    CHECK(lines.size() == 6 && lines[0].index == 3 && lines[1].of == kind::single && lines[2].of == kind::single);
}

// ---- Words ------------------------------------------------------------------------------------------------------------

TEST(lengths, "Design guide §8: lengths and places as words; the place never runs ahead of the sound") {
    CHECK(song_length(59500) == L"1:00" && place_in_song(59500) == L"0:59" && song_length(245000) == L"4:05");
    CHECK(long_length(42 * 60000) == L"42m" && long_length(78 * 60000) == L"1h 18m");
    CHECK(count_of(1, L"song") == L"1 song" && count_of(0, L"song") == L"0 songs");
}

TEST(days, "Design guide §8: when something was, by the calendar") {
    std::tm d{};
    d.tm_hour = 1, d.tm_mday = 20, d.tm_mon = 5, d.tm_year = 126, d.tm_isdst = -1;
    const std::time_t now = std::mktime(&d);
    const auto ago = [&](int hours) { return gone_by((static_cast<int64_t>(now) - int64_t{hours} * 3600) * 1000, now); };
    CHECK(ago(0) == L"today" && ago(2) == L"yesterday" && ago(72) == L"3 days ago");
    CHECK(ago(8 * 24) == L"a week ago" && ago(20 * 24) == L"2 weeks ago" && ago(100 * 24) == L"in March" && ago(300 * 24) == L"in August 2025");
}
