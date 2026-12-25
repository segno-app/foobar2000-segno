#include "bench.h"
#include "choose.h"
#include "look/measures.h"
#include "ui/menus.h"
#include "ui/now_playing.h"
#include "ui/queue_lines.h"
#include "window/popup_menu.h"

using namespace segno;

static album album_with(const bench& b, std::string_view id) { return *std::ranges::find(b.segno.all, id, &album::id); }

TEST(menu_album, "FB-UI-05: an album's menu has the guide's words in its order, and the first word says what its Play does") {
    bench b;
    const auto& t = b.f.tools();
    CHECK(words_of(album_menu(t, album_with(b, "a-11"))) == L"Play, Shuffle, Play next, Add to queue, -, Rating, -, Show artist");
    CHECK(words_of(album_menu(t, album_with(b, "a-11"), false)) == L"Play, Shuffle, Play next, Add to queue, -, Rating");
    const menu begun = album_menu(t, album_with(b, "a-15"));
    CHECK(words_of(begun).starts_with(L"Resume song 4, Play from start, Shuffle, "));
    choose(begun, L"Play from start");
    choose(begun, L"Resume song 4");
    CHECK(b.segno.done.back() == "play a-15 3 40000" && b.segno.count("play a-15 0 0") == 1);
    choose(album_menu(t, album_with(b, "a-11")), L"Play next");
    choose(album_menu(t, album_with(b, "a-06")), L"Add to queue");
    CHECK(b.segno.count("next a-11") == 1 && b.segno.count("append a-06") == 1);
}

TEST(menu_stale, "FB-UI-05: what was chosen in a menu is done as it was read, also when the song has changed meanwhile") {
    bench b;
    const menu m = album_menu(b.f.tools(), album_with(b, "a-red"));
    CHECK(words_of(m).starts_with(L"Pause, Play from start, "));
    b.segno.play(service::album_id{"a-06"}, 0, 0);
    b.segno.done.clear();
    choose(m, L"Pause");
    CHECK((b.segno.done == std::vector<std::string>{"press 1"}));
}

TEST(menu_rating, "FB-UI-05, REQ-QUE-09: the ratings are in a menu of their own with the present one checked, which does nothing") {
    bench b;
    const menu m = album_menu(b.f.tools(), album_with(b, "a-17"));
    const auto& stars = std::ranges::find(m, L"Rating", &menu_item::words)->more;
    CHECK(words_of(stars) == L"★★★★★, ★★★★, ★★★, ★★, ★, No rating");
    CHECK(stars[0].checked && std::ranges::count(stars, true, &menu_item::checked) == 1);
    stars[0].run();
    CHECK(b.segno.count("rate") == 0);
    stars[5].run();
    CHECK(b.segno.count("rate a-17 0 5") == 1);
}

TEST(rating_of_album_only, "FB-UI-10: Now Playing and the playing song's menu offer a rating while an album plays, and none for a song that stands alone") {
    bench b;
    now_playing page(b.f.tools(), [] {});
    page.place({0, 48, 1400, 900});
    const auto rates = [&](change c = change::live) {
        page.changed(c);
        bool stars = false;
        for (int i = 0; i < page.stops(); ++i) stars |= page.told(i).name == L"Album rating";
        const menu m = playing_menu(b.f.tools());
        CHECK(stars == (std::ranges::find(m, L"Rating", &menu_item::words) != m.end()) && m.back().words == L"Show artist");
        for (size_t i = 1; i < m.size(); ++i) CHECK(!m[i].words.empty() || !m[i - 1].words.empty()); // never two lines
        return stars;
    };
    b.segno.jump(3);
    CHECK(rates());
    b.segno.remove({5, 6, 7, 8, 9});
    b.segno.remove({0, 1});
    CHECK(b.segno.now.entries[2].album_id != b.segno.now.entries[3].album_id && rates()); // three of the album are left
    b.segno.remove({0});
    CHECK(b.segno.now.current == 0 && !rates());
    b.segno.rate(b.segno.now.now->album_id, 2, 0); // somewhere else
    CHECK(!rates(change::rating));
}

TEST(menu_artist, "FB-UI-05: an artist plays by year, the newest or the best album first, or shuffled") {
    bench b;
    const auto& t = b.f.tools();
    const menu m = artist_menu(t, {.id = "r-Tessel", .name = L"Tessel", .album_count = 3});
    CHECK(words_of(m) == L"Play, Play newest, Play best rated, Shuffle, Play next, Add to queue");
    CHECK(words_of(artist_menu(t, {.id = "r-One", .album_count = 1})) == L"Play, Shuffle, Play next, Add to queue");
    for (const auto& item : m) item.run();
    CHECK(b.segno.count("play artist r-Tessel") == 4 && b.segno.count("play artist r-Tessel 1") == 1 && b.segno.count("play artist r-Tessel 0 mixed") == 1 && b.segno.count("artist append r-Tessel") == 1);
}

TEST(menu_playlist, "FB-UI-05: a playlist that plays can be paused and started again") {
    bench b;
    const auto& t = b.f.tools();
    const playlist l{.id = "p1", .name = L"Road Trip", .song_count = 9};
    CHECK(words_of(playlist_menu(t, l)) == L"Play, Shuffle, Play next, Add to queue");
    choose(playlist_menu(t, l), L"Play");
    CHECK(words_of(playlist_menu(t, l)).starts_with(L"Pause, Play from start, "));
    choose(playlist_menu(t, l), L"Pause");
    CHECK(words_of(playlist_menu(t, l)).starts_with(L"Resume, "));
    CHECK(playlist_menu(t, {.id = "p2"}).empty()); // without songs
    CHECK(words_of(playlist_menu(t, {.id = "p2", .song_count = 9, .read_only = false})) == L"Play, Shuffle, Play next, Add to queue, -, Delete playlist…");
    CHECK(words_of(playlist_menu(t, {.id = "p2", .read_only = false})) == L"Delete playlist…");
}

TEST(menu_queue_row, "FB-UI-05: a right click on a song in the queue selects it, unless it is one of several that are selected") {
    queue_bench b;
    CHECK(words_of(b.at(b.row(2))) == L"Play, Play next, -, Show album, Show artist, -, Remove from queue");
    choose(b.at(b.row(2)), L"Play next");
    CHECK(b.segno.count("move 2 to 1") == 1);
    b.settle();
    b.f.press(b.row(3), false), b.f.release(b.row(3));
    b.f.press(b.row(5), {false, false, true}), b.f.release(b.row(5));
    b.f.press(b.row(4), {false, true}), b.f.release(b.row(4));
    choose(b.at(b.row(5)), L"Remove 2 songs from queue");
    CHECK(b.segno.count("remove 3 5") == 1);
    b.settle();
    choose(b.at(b.row(6)), L"Remove from queue");
    CHECK(b.segno.count("remove 6") == 1);
}

TEST(menu_queue_album, "FB-UI-05: an album's heading in the queue stands for its songs") {
    queue_bench b;
    CHECK(words_of(b.at(b.heading())) == L"Play next, New queue from here, -, Show album, Show artist, -, Remove album from queue");
    choose(b.at(b.heading()), L"New queue from here");
    CHECK(b.segno.done.back().starts_with("play a-red-1 a-red-2 ") && b.segno.done.back().ends_with(" a-23-8 0 0"));
    b.settle();
    choose(b.at(b.heading()), L"Remove album from queue");
    CHECK(b.segno.count("remove 0 1 2 3 4 5 6 7 8 9") == 1);
}

TEST(menu_queue_changed, "FB-UI-05, REQ-QUE-02: a menu of the queue does nothing once another list has come into its place") {
    queue_bench b;
    const menu m = b.at(b.row(2));
    b.segno.play(service::album_id{"a-06"}, 0, 0);
    b.segno.done.clear();
    for (const wchar_t* words : {L"Play", L"Play next", L"Remove from queue"}) choose(m, words);
    CHECK(b.segno.done == std::vector<std::string>{"refused"});
}

TEST(menu_opens_page, "FB-UI-05: Show album leads to its page, also after the page with the menu has gone") {
    queue_bench b;
    const menu m = b.at(b.row(2));
    b.f.show_queue(false);
    b.f.open(section::artists);
    choose(m, L"Show album");
    b.settle();
    CHECK(b.segno.count("album a-red") == 1 && b.f.can_go(-1));
}

TEST(menu_places, "FB-UI-05: the menu of what the mouse is on, of what has the keyboard, and of what plays") {
    bench b;
    const auto at = [&](float x, float y) {
        std::optional<point> place = point{x, y};
        return words_of(b.f.menu_at(place));
    };
    CHECK(at(60, 860).starts_with(L"Pause, Play from start, ") && at(60, 860).ends_with(L"Show album, Show artist")); // the player bar's song
    CHECK(at(700, 870).empty() && at(700, 20).empty());
    std::optional<point> keys;
    CHECK(b.f.menu_at(keys).empty()); // nothing has the keyboard
    for (int i = 0; i < 10; ++i) b.f.tab(false);
    keys.reset();
    CHECK(words_of(b.f.menu_at(keys)).ends_with(L"Show artist") && keys && inside({0, 48, 1400, 836}, *keys));
    b.f.show_now_playing(true);
    b.f.step(at_once);
    CHECK(at(300, 300).starts_with(L"Pause, Play from start, "));
}

TEST(menu_windows, "FB-UI-05: Windows gets the words with their keys, lines, checks and the menu at the side") {
    const menu m{{L"Rock & Roll", [] {}, L"Del"}, {}, {.words = L"Rating", .more = {{.words = L"★", .run = [] {}, .checked = true}}}, {.words = L"Off"}};
    std::vector<const menu_item*> choices;
    const HMENU made = make_menu(m, choices);
    wchar_t words[40]{};
    GetMenuStringW(made, 0, words, 40, MF_BYPOSITION);
    CHECK(std::wstring_view(words) == L"Rock && Roll\tDel" && GetMenuItemCount(made) == 4);
    CHECK(GetMenuState(made, 1, MF_BYPOSITION) & MF_SEPARATOR);
    CHECK(GetMenuState(GetSubMenu(made, 2), 0, MF_BYPOSITION) & MF_CHECKED);
    CHECK(GetMenuState(made, 3, MF_BYPOSITION) & MF_GRAYED);
    CHECK(choices.size() == 3 && choices[GetMenuItemID(GetSubMenu(made, 2), 0) - 1]->words == L"★");
    DestroyMenu(made);
}

TEST(menu_below_button, "Design guide §7: a menu opens below its button with a gap, and leaves button and gap free when there is only room above") {
    const HWND panel = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 100, 50, 400, 300, nullptr, nullptr, nullptr, nullptr);
    const menu_place place = menu_place_of(panel, {20, 40, 56, 76}, 1.5f);
    DestroyWindow(panel);
    CHECK(place.at.x == 100 + 30 && place.at.y == 50 + 120);
    CHECK(place.free.top == 50 + 54 && place.free.bottom == place.at.y && place.free.left == 130 && place.free.right == 184);
}

TEST(gap_index, "REQ-QUE-02: a gap between two rows and the place the moved ones have afterwards") {
    CHECK(index_in_gap({{2, ""}, {3, ""}}, 5) == 3 && index_in_gap({{2, ""}, {5, ""}}, 3) == 2 && index_in_gap({{7, ""}}, 0) == 0 && index_in_gap({{3, ""}, {4, ""}}, 3) == 3);
}
