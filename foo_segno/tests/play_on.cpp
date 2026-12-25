#include "bench.h"
#include "ui/flyout.h"
#include "ui/output.h"
#include "ui/playing.h"

using namespace segno;

namespace {

constexpr point play_on{1201, 868}, playing_play_on{1051, 732};

// Play On stands above its button, 300 wide and 8 from the panel's edge; its three rows are 44 high.
constexpr point row(int n) { return {1200, 868 - 16 - 4 - 6 - 44 * (3 - static_cast<float>(n)) + 22}; }

std::wstring rows_of(service& s) {
    std::wstring all;
    for (const auto& r : devices_of(s).rows) all += (r.checked ? L"*" : r.waits ? L"~" : L"") + r.words + (r.aside.empty() ? L"" : L" " + r.aside) + L", ";
    return all;
}

} // namespace

TEST(play_on_rows, "REQ-CON-08, design guide §5: Play On has a check at the device that has the music, a ring at the one it goes to, and says where the volume is") {
    stand_in s;
    CHECK(rows_of(s) == L"*This PC Playing, Pixel 9, Kitchen, " && devices_of(s).note.empty());
    s.play_on("phone");
    CHECK(rows_of(s) == L"*This PC Playing, ~Pixel 9, Kitchen, ");
    CHECK(news_of_device(s.live(), 0) == L"Moving to Pixel 9…");
    s.pass(1);
    s.press(service::button::pause);
    CHECK(rows_of(s) == L"This PC, *Pixel 9 Paused, Kitchen, " && devices_of(s).note == L"Volume is set on Pixel 9 while it plays.");
    s.play_on("here");
    CHECK(news_of_device(s.live(), 0) == L"Starting on this PC…");
}

TEST(play_on_moves, "REQ-QUE-06: a click on another device moves the music there, and its button takes the place of the volume") {
    bench b;
    b.click(play_on);
    b.click(row(0)); // it plays here already
    CHECK(b.segno.count("on ") == 0);
    b.click(play_on);
    b.click(row(1));
    CHECK(b.segno.count("on phone") == 1);
    b.settle();
    const float loud = b.segno.volume();
    b.click({1300, 868}); // where the volume was
    CHECK(b.segno.volume() == loud);
    b.click(row(0));
    b.settle();
    b.click({1300, 868});
    CHECK(b.segno.count("on here") == 1 && b.segno.volume() != loud);
}

TEST(play_on_lost, "REQ-CON-09: a device that Segno lost is said with the place where it stopped, and it is not one to choose") {
    bench b;
    b.segno.now.lost = live::lost_device{L"Pixel 9", device_kind::phone};
    b.segno.now.state = live::state::paused;
    b.segno.now.devices.erase(b.segno.now.devices.begin() + 1);
    b.segno.now.devices[0].plays = false;
    CHECK(news_of_device(b.segno.live(), 101000) == L"Pixel 9 is offline · stopped at 1:41" && news_of_device(b.segno.live(), 101000, true) == L"Pixel 9 is offline");
    CHECK(rows_of(b.segno) == L"This PC, Kitchen, " && devices_of(b.segno).note.empty());
    CHECK(device_of(b.segno.live())->offline && playing_sign(b.segno.live()) == device_sign(device_kind::phone));
    b.segno.tell(change::live);
    b.settle();
    b.f.pointer(play_on);
    b.f.step(at_once);
    CHECK(b.f.tip().words == L"Play on: Pixel 9, offline");
    b.segno.now.lost.reset();
    CHECK(rows_of(b.segno) == L"*This PC Paused, Kitchen, "); // nobody has the music: it would play here
}

TEST(play_on_in_now_playing, "REQ-QUE-06, FB-UI-03: Play On is in Now Playing's row too") {
    bench b;
    b.f.show_now_playing(true);
    b.settle();
    b.f.pointer(playing_play_on);
    b.f.step(at_once);
    CHECK(b.f.tip().words == L"Play on: This PC");
    b.click(playing_play_on);
    b.click({playing_play_on.x, 732 - 18 - 8 - 6 - 44 - 22});
    CHECK(b.segno.count("on phone") == 1);
}

TEST(flyout_closes, "Design guide §7: a press elsewhere and Esc close a flyout and do nothing else") {
    bench b;
    b.click(play_on);
    b.click(play_on); // also on its own button
    CHECK(!b.f.key({VK_ESCAPE}));
    b.click(play_on);
    b.f.resize(1400, 900); // as before every picture
    b.click({1360, 24}); // Show Queue
    CHECK(b.times == 0);
    b.click({1360, 24});
    CHECK(b.times == 1);
    b.click(play_on);
    CHECK(b.f.key({VK_ESCAPE}) && !b.f.key({VK_ESCAPE}));
    b.click(play_on);
    b.f.command({'N', true, true});
    CHECK(b.f.key({VK_ESCAPE}) && !b.f.key({VK_ESCAPE})); // that was Now Playing
}

TEST(flyout_keys, "FB-UI-06: a flyout opened by key has the keyboard at the choice, the arrows and Tab stay in it, and then the button has it again") {
    bench b;
    b.f.tab(true), b.f.tab(true); // the volume, Play On
    CHECK(b.f.key({VK_SPACE}));
    CHECK(b.f.key({VK_DOWN}) && b.f.key({VK_DOWN}) && b.f.key({VK_DOWN}) && b.f.key({VK_UP}) && b.f.key({VK_RETURN}));
    CHECK(b.segno.count("on phone") == 1);
    CHECK(b.f.key({VK_SPACE}) && b.f.tab(false) && b.f.tab(false) && b.f.tab(false)); // round to the first
    CHECK(b.f.key({VK_ESCAPE}) && b.f.key({VK_SPACE}) && b.f.key({VK_ESCAPE}));
    b.click(play_on);
    CHECK(!b.f.key({VK_SPACE}) && b.f.key({VK_DOWN}) && b.f.key({VK_SPACE})); // opened by the mouse, Space stays foobar2000's
}

TEST(flyout_steady, "What a press in a flyout acts on is what was there when it was pressed, and the row with the keyboard keeps it") {
    std::vector<std::string> names{"a", "b", "c"}, chosen;
    flyout f([] {});
    const auto make = [&] {
        flyout_content all;
        for (const auto& n : names) all.rows.push_back({.id = n, .run = [&chosen, n] { chosen.push_back(n); }});
        return all;
    };
    f.place({0, 0, 1000, 800});
    f.open({900, 700, 932, 732}, true, {.wide = 300, .row = 44}, make);
    const point last{850, 700 - 4 - 6 - 22};
    f.hover(last);
    CHECK(f.press(last, false));
    names = {"x", "y", "z"};
    f.changed();
    f.release(last);
    CHECK(chosen == std::vector<std::string>{"c"});
    f.focus(1); // y
    names = {"new", "x", "y", "z"};
    f.changed();
    CHECK(f.key({VK_RETURN}) && chosen.back() == "y");
}

TEST(flyout_long, "A flyout with many rows scrolls them within the panel, and its commands stay in sight") {
    flyout f([] {});
    int command = 0;
    f.place({0, 0, 1000, 400});
    f.open({900, 6, 936, 42}, false, {.wide = 380, .row = 52}, [&] {
        flyout_content all;
        for (int i = 0; i < 50; ++i) all.rows.push_back({.id = std::to_string(i), .run = [] {}});
        all.commands = {{.id = "n", .run = [&] { ++command; }}};
        return all;
    });
    const point foot{800, 400 - 8 - 6 - 16};
    f.hover(foot);
    CHECK(f.press(foot, false));
    f.release(foot);
    CHECK(command == 1);
    f.focus(49);
    f.step(at_once);
    f.wheel(3);
    CHECK(inside({0, 42, 1000, 400}, centre(f.focus_place())));
}
