#include "bench.h"
#include "sheet.h"
#include "ui/song_list.h"

using namespace segno;

namespace {

constexpr float high = measure::queue_row, number_wide = 32, wide = 400;
point number_of(int row) { return {8, (static_cast<float>(row) + 0.5f) * high}; }
point title_of(int row) { return {200, number_of(row).y}; }

// Three songs of an album with their numbers, the last one no longer in the library.
struct numbered {
    bench b;
    std::vector<size_t> played;
    int carried = 0;
    page_tools tools = b.f.tools();
    std::unique_ptr<song_list> list;
    numbered() {
        tools.drag = [this](dragged) { ++carried; };
        list = std::make_unique<song_list>(tools, song_list::look{.row = high, .title = type::body, .title_now = type::body, .fine = type::minor, .number = number_wide, .length = 44},
            song_list::actions{.play = [this](const song_line& l) { played.push_back(l.index); }, .drag_of = [](size_t) { return dragged{.title = L"One"}; }});
        list->show({{.number = L"1", .title = L"One", .song_id = "1", .index = 0}, {.number = L"2", .title = L"Two", .song_id = "2", .index = 1}, {.number = L"3", .title = L"Three", .song_id = "3", .index = 2, .missing = true}});
        list->lay(0, 0, wide);
    }
    // The mouse rests there until ▶ has come.
    void rest(point at) { list->hover(at), list->step({measure::hover_rest + 0.01f}), list->step(at_once), list->hover(at); }
    void click(point at, mouse_press how = {}) { list->press(at, how), list->release(at); }
    size_t selected() const { return list->selected().size(); }
};

} // namespace

TEST(number_plays, "REQ-P-05, design guide §6: in the row under the mouse ▶ stands in the place of the number and plays at once; elsewhere a click selects, and a double click plays") {
    numbered n;
    n.rest(title_of(1));
    CHECK(n.list->tip().words.empty());
    n.click(title_of(1));
    CHECK(n.played.empty() && n.selected() == 1);
    n.click(title_of(1), true);
    CHECK(n.played == std::vector<size_t>{1});
    n.rest(number_of(0));
    CHECK(n.list->tip().words == L"Play" && n.selected() == 1);
    n.click(number_of(0));
    CHECK(n.played == (std::vector<size_t>{1, 0}) && n.selected() == 1 && n.list->selected()[0].index == 1); // it changes no selection
    n.click(number_of(0), true); // the second one of a double click
    CHECK(n.played.size() == 2);
    n.list->press(number_of(0), false), n.list->release(title_of(0)); // let go elsewhere
    CHECK(n.played.size() == 2);
}

TEST(number_first_seen, "REQ-P-05: a click on the number selects as long as ▶ is not there, and with Ctrl or Shift, and on a song that is not in the library") {
    numbered n;
    n.list->hover(number_of(0));
    n.click(number_of(0));
    CHECK(n.played.empty() && n.selected() == 1);
    n.rest(number_of(1));
    n.click(number_of(1), {false, true});
    CHECK(n.played.empty() && n.selected() == 2);
    n.click(number_of(1), {false, false, true});
    CHECK(n.played.empty());
    n.rest(number_of(2));
    CHECK(n.list->tip().words.empty());
    n.click(number_of(2));
    CHECK(n.played.empty() && n.selected() == 1);
}

TEST(number_pauses, "REQ-P-05: in the row of the song that plays Pause stands in the place of the number, and once it is paused ▶ goes on with it") {
    numbered n;
    n.list->playing(1, L'x');
    n.rest(number_of(1));
    CHECK(n.list->tip().words == L"Pause");
    n.click(number_of(1));
    CHECK(n.b.segno.now.state == live::state::paused && n.list->tip().words == L"Resume");
    n.click(number_of(1));
    CHECK(n.b.segno.now.state == live::state::playing && n.b.segno.count("press") == 2 && n.played.empty() && n.selected() == 0);
    n.list->press(title_of(1), false), n.list->press(title_of(1), true);
    CHECK(n.played == std::vector<size_t>{1}); // a double click starts it again, as Enter does
}

TEST(number_dragged, "REQ-BRW-08: a song can be dragged from its ▶ too, and then nothing plays") {
    numbered n;
    n.rest(number_of(0));
    n.list->press(number_of(0), false);
    n.list->drag({40, number_of(0).y + 20});
    CHECK(n.carried == 1);
    n.list->cancel();
    n.list->release(number_of(0));
    CHECK(n.played.empty());
}

TEST(number_row_used, "FB-UI-06, REQ-P-05: a screen reader does with a row what its ▶ does, and Pause with the one that plays") {
    numbered n;
    n.list->playing(1, L'x');
    n.list->use(0, 0);
    CHECK(n.played == std::vector<size_t>{0} && n.b.segno.count("press") == 0);
    n.list->use(0, 1);
    CHECK(n.played.size() == 1 && n.b.segno.now.state == live::state::paused);
}

TEST(number_drawn, "Design guide §6: ▶ takes the place of the number and of the playing sign, only in the row under the mouse, and gets brighter under it") {
    numbered n;
    sheet s(static_cast<int>(wide), static_cast<int>(high) * 3);
    n.b.p.use(s.dc.Get());
    const paints c = neutral_paints(false);
    const auto shown = [&](int row) {
        s.draw([&] { n.list->draw(n.b.p, c); });
        std::vector<int> all;
        for (int y = row * static_cast<int>(high) + 4; y < (row + 1) * static_cast<int>(high) - 4; ++y)
            for (int x = 0; x < static_cast<int>(number_wide) - 8; ++x) all.push_back(s.green(x, y));
        return all;
    };
    const auto brightest = [](const std::vector<int>& of) { return std::ranges::max(of); };
    const auto one = shown(0), two = shown(1);
    CHECK(brightest(one) > 60 && one != two);
    n.rest(title_of(0));
    const auto beside = shown(0);
    CHECK(brightest(beside) > brightest(one) && shown(1) == two);
    n.rest(title_of(1));
    CHECK(shown(1) == beside && shown(0) == one); // the same sign in each row, and no number behind it
    n.rest(number_of(1));
    CHECK(brightest(shown(1)) > brightest(beside));
    n.rest(title_of(1));
    n.list->playing(1, L'x');
    const auto pause = shown(1);
    CHECK(pause != beside);
    n.b.segno.press(service::button::pause);
    CHECK(shown(1) == beside);
}

TEST(queue_row_plays, "REQ-P-05: in the queue ▶ goes to that song, by the number in an album and on the cover of a single song; an album's heading has none") {
    queue_bench b;
    const float left = 1400 - measure::queue + measure::queue_side; // of the numbers and covers
    const auto rest_and_click = [&](point at) {
        b.f.pointer(at), b.f.step({measure::hover_rest + 0.01f}), b.f.step(at_once);
        b.click(at);
        b.settle();
    };
    rest_and_click({left + 5, b.row(2).y});
    CHECK(b.segno.count("jump 2") == 1);
    rest_and_click({left + 5, b.row(2).y});
    CHECK(b.segno.count("jump") == 1 && b.segno.now.state == live::state::paused);
    rest_and_click({left + 20, b.heading().y});
    CHECK(b.segno.count("jump") == 1 && b.segno.now.state == live::state::paused);

    b.segno.play(service::song_ids{{"a-red-1", "a-23-1", "a-red-2"}}, 0, 0);
    b.settle();
    rest_and_click({left + 5, b.top + 1.5f * measure::queue_single});
    CHECK(b.segno.count("jump 1") == 1 && b.segno.now.now->song_id == "a-23-1");
}

TEST(queue_cover_first_seen, "REQ-P-05: in the queue a click on a single song's cover selects as long as ▶ is not there, as on a number") {
    queue_bench b;
    b.segno.play(service::song_ids{{"a-red-1", "a-23-1", "a-red-2"}}, 0, 0);
    b.settle();
    b.f.pointer({}); // so that it has not rested there before
    b.click({1400 - measure::queue + measure::queue_side + 5, b.top + 1.5f * measure::queue_single});
    CHECK(b.segno.count("jump") == 0);
    b.f.key({VK_DELETE});
    b.settle();
    CHECK(b.segno.count("remove 1") == 1);
}