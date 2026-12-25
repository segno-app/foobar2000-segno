#include "bench.h"
#include "draw/cover.h"
#include "sheet.h"
#include "ui/result_tiles.h"
#include "ui/song_list.h"
#include "ui/tiles.h"

using namespace segno;

namespace {

constexpr float song_row_high = measure::queue_single, song_side = measure::result_song_cover;
point song_cover(int row) { return {10, (static_cast<float>(row) + 0.5f) * song_row_high}; }

// Three songs in rows with covers, as in a search, and what a click there did.
struct shown_songs {
    bench b;
    std::vector<size_t> played;
    std::vector<dragged> carried;
    page_tools tools = b.f.tools();
    std::unique_ptr<song_list> list;
    shown_songs() {
        tools.drag = [this](dragged d) { carried.push_back(std::move(d)); };
        list = std::make_unique<song_list>(tools, song_list::look{.row = song_row_high, .title = type::body, .title_now = type::body, .fine = type::minor, .length = 44, .cover = song_side},
            song_list::actions{.play = [this](const song_line& l) { played.push_back(l.index); }, .drag_of = [this](size_t line) { return dragged{.title = list->lines()[line].title}; }});
        show(L"One");
    }
    void show(const wchar_t* first) {
        list->show({{.of = song_line::kind::single, .title = first, .song_id = "1", .index = 0}, {.of = song_line::kind::single, .title = L"Two", .song_id = "2", .index = 1},
            {.of = song_line::kind::single, .title = L"Three", .song_id = "3", .index = 2}});
        list->lay(0, 0, 400);
    }
    void stand(point at) { list->hover(at), list->step({}), list->hover(at); } // ▶ comes with the next picture
    void click(point at, bool twice = false) { stand(at), list->press(at, twice), list->release(at); }
};

int brightest(const sheet& s, rect r) {
    int most = 0;
    for (int y = static_cast<int>(r.top); y < static_cast<int>(r.bottom); ++y)
        for (int x = static_cast<int>(r.left); x < static_cast<int>(r.right); ++x) most = std::max(most, s.green(x, y));
    return most;
}

} // namespace

TEST(row_cover_plays, "REQ-P-05, design guide §4: in a row a click on the cover plays and does not select, beside it it selects") {
    shown_songs s;
    s.click(song_cover(1));
    CHECK(s.played == std::vector<size_t>{1} && s.list->selected().empty());
    s.click(song_cover(1), true); // the second one of a double click
    CHECK(s.played.size() == 1);
    s.click({200, song_cover(2).y});
    CHECK(s.played.size() == 1 && s.list->selected().size() == 1 && s.list->selected()[0].index == 2);
    s.list->press(song_cover(0), false), s.list->release(song_cover(2)); // let go elsewhere
    CHECK(s.played.size() == 1);
}

TEST(row_cover_goes_on, "REQ-P-05: on the cover of the song that plays a click pauses; once it is paused it goes on") {
    shown_songs s;
    s.stand(song_cover(1));
    CHECK(s.list->tip().words == L"Play" && width(s.list->tip().of) == song_side);
    s.list->playing(1, L'x');
    CHECK(s.list->tip().words == L"Pause");
    s.click(song_cover(1));
    CHECK(s.played.empty() && s.list->selected().empty() && s.b.segno.count("press") == 1 && s.b.segno.now.state == live::state::paused);
    s.b.segno.done.clear();
    s.stand(song_cover(1));
    CHECK(s.list->tip().words == L"Resume");
    s.click(song_cover(1));
    CHECK(s.played.empty() && s.b.segno.count("press") == 1 && s.b.segno.now.state == live::state::playing);
}

TEST(row_cover_dragged, "REQ-BRW-08: a song can be dragged from its cover too, and then nothing plays") {
    shown_songs s;
    s.stand(song_cover(1));
    s.list->press(song_cover(1), false);
    s.list->drag({40, song_cover(1).y + 20});
    CHECK(s.carried.size() == 1 && s.carried[0].title == L"Two");
    s.list->cancel();
    s.list->release(song_cover(1));
    CHECK(s.played.empty());
}

TEST(row_cover_replaced, "What has come into the place of a song between press and release does not play") {
    shown_songs s;
    s.stand(song_cover(0));
    s.list->press(song_cover(0), false);
    s.show(L"Another");
    s.list->release(song_cover(0));
    CHECK(s.played.empty());
    s.list->press(song_cover(0), false);
    s.show(L"Another"); // the same songs again
    s.list->release(song_cover(0));
    CHECK(s.played.size() == 1);
}

TEST(result_cover_plays, "Design guide §4: a click on an album's cover in a search plays it, or resumes it; one on an artist's picture opens the artist") {
    bench b;
    int opened = 0, played = 0;
    const result_tiles::actions count{.open = [&](size_t) { ++opened; }, .play = [&](size_t) { ++played; }};
    const point on_cover{measure::result_side + 26, 32}, beside{200, 32};
    const auto stand = [](part& p, point at) { p.hover(at), p.step({}), p.hover(at); };
    const auto click = [&](part& p, point at) { stand(p, at), p.press(at, false), p.release(at); };

    result_tiles albums(b.f.tools(), L"Albums", count);
    albums.show({{"x", {.left_in = 4}, L"Album", L"Artist"}}, false);
    albums.lay(0, 0, 400);
    stand(albums, on_cover);
    CHECK(albums.tip().words == L"Resume song 4");
    click(albums, on_cover);
    CHECK(played == 1 && opened == 0);
    albums.press(on_cover, true), albums.release(on_cover); // of a double click
    CHECK(played == 1 && opened == 0);
    click(albums, beside);
    CHECK(played == 1 && opened == 1 && albums.tip().words.empty());

    result_tiles artists(b.f.tools(), L"Artists", count);
    artists.show({{"y", cover_of(b.segno.live(), artist{.id = "y"}), L"Artist", L""}}, false);
    artists.lay(0, 0, 400);
    click(artists, on_cover);
    CHECK(played == 1 && opened == 2 && artists.tip().words.empty());
}

TEST(row_play_at_once, "FB-UI-07, design guide §4: in a row ▶ comes with the next picture, on a tile the mouse rests first; it is all of a cover without marks, and a disc in the corner of one with marks") {
    const live l;
    const marked_cover of;
    const rect small_one{0, 0, 63, 63}, cover{0, 0, 64, 64};
    const point on_disc{19, 45}, beside{50, 5};
    cover_hover row(true), tile;
    for (cover_hover* const one : {&row, &tile}) one->hover(one->find(l, of, 0, cover, beside));
    CHECK(!row.pointed().on_play && row.step({}) == 0 && row.coming(0) == 1 && row.coming(1) == 0 && row.step({}) == never);
    CHECK(row.find(l, of, 0, small_one, beside).on_play && !row.find(l, of, 1, small_one, beside).on_play);
    CHECK(row.find(l, of, 0, cover, on_disc).on_play && !row.find(l, of, 0, cover, beside).on_play);
    CHECK(tile.step({}) > 0.1f && tile.coming(0) == 0);
    tile.step({measure::hover_rest + 0.01f}), tile.step(at_once);
    CHECK(tile.coming(0) == 1 && !tile.find(l, of, 0, cover, beside).on_play && tile.find(l, of, 0, cover, on_disc).on_play);
}

TEST(result_playing, "Design guide §5: a found album or artist that plays has the sign before its name, and a screen reader says so") {
    bench b;
    const auto& l = b.segno.live();
    const album& playing = *std::ranges::find(b.segno.all, l.now->album_id, &album::id);
    result_tiles found(b.f.tools(), L"Albums", {});
    found.show({{"a", cover_of(l, playing), L"This", L""}, {"b", cover_of(l, artist{.id = l.now->artist_id}), L"Theirs", L""}, {"c", {}, L"Other", L""}}, false);
    found.lay(0, 0, 400);
    CHECK(found.told(0, 0).name.ends_with(L"Playing") && found.told(0, 1).name.ends_with(L"Playing") && !found.told(0, 2).name.ends_with(L"Playing"));
    const paints c = neutral_paints(false);
    CHECK(&playing_ink(l, c) == &c.accent);
    b.segno.now.elsewhere = L"Pixel 9";
    CHECK(&playing_ink(l, c) == &c.ink_secondary);
}

TEST(artist_playing, "Design guide §5: the artist who plays has the sign before a name that stays white, and none on the picture; a screen reader says so") {
    bench b;
    sheet s(200, 260);
    b.p.use(s.dc.Get());
    const paints c = neutral_paints(false);
    tiles t(b.f.tools(), {.gap = 20, .most = 160, .words = 2}, {.open = [](size_t) {}});
    const auto show = [&](std::string id) {
        t.show({{.name = L"A", .other_id = std::move(id), .round = true}});
        t.lay(0, 0, 160);
        s.draw([&] { t.draw(b.p, c); });
    };
    const rect name_line{0, 160 + measure::tile_words_gap, 160, 160 + measure::tile_words_gap + 19}, before_name{60, name_line.top, 74, name_line.bottom};
    show("somebody");
    CHECK(brightest(s, before_name) == 0 && brightest(s, name_line) > 200 && t.told(0, 0).name == L"A");
    show(b.segno.now.now->artist_id);
    CHECK(brightest(s, before_name) > 150 && t.told(0, 0).name == L"A · Playing");
    const int corner_mark = brightest(s, at(7, 133, 20, 20));
    show("somebody");
    CHECK(brightest(s, at(7, 133, 20, 20)) == corner_mark);
    b.segno.press(service::button::pause);
    b.segno.now.elsewhere = L"Pixel 9";
    CHECK(t.told(0, 0).name == L"A");
    show(b.segno.now.now->artist_id);
    CHECK(t.told(0, 0).name == L"A · Paused on Pixel 9");
}

TEST(row_cover_dark, "Design guide §4: under the mouse a cover in a row gets dark and has the bare sign, with a ring exactly when it resumes") {
    bench b;
    sheet s(400, 64);
    b.p.use(s.dc.Get());
    b.settle();
    const paints c = neutral_paints(false);
    result_tiles one(b.f.tools(), L"Albums", {.open = [](size_t) {}, .play = [](size_t) {}});
    const rect cover = at(measure::result_side, 6, 52, 52);
    const point m = centre(cover);
    const auto shown = [&](int left_in) {
        one.show({{"x", {.face = {b.segno.all[0].cover}, .heard = 0.5f, .left_in = left_in}, L"", L""}}, false);
        one.lay(0, 0, 400);
        for (int i = 0; i < 2; ++i) s.draw([&] { one.draw(b.p, c); }), b.settle();
        b.f.tools().covers.step(at_once);
        s.draw([&] { one.draw(b.p, c); });
    };
    const auto rest = [&] { one.hover(m), one.step({measure::hover_rest + 0.01f}), one.step(at_once), s.draw([&] { one.draw(b.p, c); }); };
    const int x = static_cast<int>(cover.left) + 6, y = 32;
    const rect ring = at(m.x + 12, m.y - 4, 4, 8); // at the right, which is heard
    shown(0);
    const int before = s.green(x, y);
    rest();
    CHECK(before > 20 && std::abs(s.green(x, y) - static_cast<int>(static_cast<float>(before) * 0.55f)) <= 2);
    CHECK(brightest(s, at(m.x - 5, m.y - 5, 10, 10)) > 220);
    CHECK(brightest(s, ring) < 200);
    one.hover({});
    s.draw([&] { one.draw(b.p, c); });
    CHECK(s.green(x, y) == before);
    shown(4);
    rest();
    CHECK(brightest(s, ring) > 220);
}

TEST(playlist_cover_plays, "Design guide §4, §5: the playlist that the queue came from has the playing sign on its cover and no Play; paused, Play goes on with it") {
    bench b;
    tiles t(b.f.tools(), {.gap = 20, .most = 160}, {.open = [](size_t) {}, .play = [](size_t) {}});
    t.show({{.name = L"Quiet Mornings", .other_id = "p2"}});
    t.lay(0, 0, 160);
    const point play{20, 140};
    const auto rest = [&] { t.hover({}), t.hover(play), t.step({measure::hover_rest + 0.01f}), t.step(at_once), t.hover(play); };
    rest();
    CHECK(t.tip().words == L"Play" && t.told(0, 0).name.find(L"Playing") == std::wstring::npos);
    b.segno.now.playlist_id = "p2";
    rest();
    CHECK(t.tip().words.empty() && t.told(0, 0).name.ends_with(L"Playing"));
    b.segno.now.state = live::state::paused;
    rest();
    CHECK(t.tip().words == L"Resume");
}

TEST(cover_generated, "Design guide §4: a transparent picture made by Segno has no edge, no ground and no cut corners") {
    painter p;
    sheet s(100, 100);
    p.use(s.dc.Get());
    const std::vector<uint32_t> pixels(size_t{64} * 64, 0xFF808080);
    const auto bits = upload_cover(p, pixels);
    s.draw([&] { draw_cover(p, neutral_paints(false), {0, 0, 100, 100}, bits.Get(), true); });
    CHECK(s.green(0, 0) == 0x80 && s.green(50, 0) == 0x80);
}

TEST(cover_of_four, "Design guide §4: four covers in the place of one have its round corners and its edge, and meet without a gap") {
    bench b;
    sheet s(200, 200);
    b.p.use(s.dc.Get());
    b.settle();
    const paints c = neutral_paints(false);
    const cover_face four = face_of(b.segno.lists[1]);
    CHECK(four.four.size() == 4);
    const auto draw = [&] { s.draw([&] { draw_picture(b.p, c, {0, 0, 200, 200}, b.f.tools().covers, four); }); };
    draw(), b.settle(), draw();
    b.f.tools().covers.step(at_once);
    draw();
    for (const int x : {0, 199})
        for (const int y : {0, 199}) CHECK(s.green(x, y) == 0);
    CHECK(s.green(50, 100) > 8 && s.green(100, 50) > 8);
}

TEST(tile_under_menu, "FB-UI-05: a cover keeps its mark while its menu is open, wherever the mouse goes meanwhile") {
    bench b;
    sheet s(1400, 900);
    b.p.use(s.dc.Get());
    const auto picture = [&] {
        b.f.step(at_once);
        s.draw([&] { b.f.draw(); });
        std::vector<int> all;
        for (int y = 60; y < 400; y += 2)
            for (int x = 0; x < 400; x += 2) all.push_back(s.red(x, y));
        return all;
    };
    b.f.open(section::albums), b.settle(), picture(), b.settle();
    const auto plain = picture();
    b.f.pointer(point{100, 200}), b.pass(1);
    const auto marked = picture();
    CHECK(marked != plain);
    b.f.menu_open(true);
    CHECK(picture() == marked);
    b.f.pointer(point{700, 700});
    CHECK(picture() == marked);
    b.f.menu_open(false);
    CHECK(picture() == plain);
}
