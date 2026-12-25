#include "bench.h"

using namespace segno;

namespace {
// As the window does: first what has the keyboard, then the panel's own keys. false: it is foobar2000's.
bool press(bench& b, unsigned code, bool again = false) {
    const key_press k{.code = code, .again = again};
    return b.f.key(k) || b.f.command(k);
}
constexpr service::button pause = service::button::pause, play = service::button::play;
std::string pressed(service::button b) { return "press " + std::to_string(static_cast<int>(b)); }
} // namespace

TEST(key_space, "FB-UI-06: Space plays and pauses on every page, and presses the button that the Tab key has gone to instead") {
    bench b;
    CHECK(press(b, VK_SPACE) && b.segno.now.state == live::state::paused);
    b.settle();
    CHECK(press(b, VK_SPACE) && b.segno.now.state == live::state::playing);
    b.settle();
    CHECK(press(b, VK_SPACE, true) && b.segno.now.state == live::state::playing); // held
    b.f.show_now_playing(true), b.settle();
    CHECK(press(b, VK_SPACE) && b.segno.count(pressed(pause)) == 2);
    b.f.show_now_playing(false), b.settle();
    b.segno.done.clear();
    CHECK(b.f.tab(false) && press(b, VK_SPACE) && b.segno.count("press") == 0);
}

TEST(key_space_not, "FB-UI-06: without songs, on the sign-in page and while a flyout is open Space is not the panel's") {
    bench b;
    b.f.show_now_playing(true), b.settle();
    for (int i = 0; i < b.f.parts()[0]->stops(); ++i)
        if (const spoken s = b.f.parts()[0]->told(i); s.name.starts_with(L"Play on")) b.click(centre(s.at));
    CHECK(b.f.parts()[0]->name().starts_with(L"Play on"));
    b.segno.done.clear();
    b.f.command({VK_SPACE});
    CHECK(b.segno.count("press") == 0);
    b.f.key({VK_ESCAPE}), b.settle();
    b.segno.empty(), b.settle();
    CHECK(!b.f.command({VK_SPACE}));
    bench out({}, false);
    CHECK(!out.f.command({VK_SPACE}));
}

TEST(key_letters, "FB-UI-06: N and P are the next and the previous song and the arrow keys 10 seconds in Now Playing, and foobar2000's on other pages") {
    bench b;
    for (const unsigned code : {static_cast<unsigned>('N'), static_cast<unsigned>('P')}) CHECK(!press(b, code));
    b.f.show_now_playing(true), b.settle();
    const int was = b.segno.now.current;
    CHECK(press(b, 'N') && b.segno.now.current == was + 1);
    b.settle();
    CHECK(press(b, 'N', true) && b.segno.now.current == was + 1); // held
    b.segno.seek(1000), b.settle();
    CHECK(press(b, 'P') && b.segno.now.current == was);
    b.segno.seek(60000), b.settle();
    b.segno.done.clear();
    const auto place = b.segno.place();
    CHECK(press(b, VK_RIGHT) && b.segno.done.back() == "seek " + std::to_string(place + 10000));
    CHECK(press(b, VK_LEFT) && b.segno.done.back() == "seek " + std::to_string(place));
    // The same on the waveform itself.
    const auto parts = b.f.parts();
    auto& page = *parts[0];
    for (int i = 0; i < page.stops(); ++i)
        if (page.told(i).name == L"Seek") page.focus(i), CHECK(page.told(i).step == 10);
    CHECK(page.key({VK_RIGHT}) && b.segno.done.back() == "seek " + std::to_string(place + 10000));
    CHECK(!b.f.key({.code = 'N', .ctrl = true}));
}

TEST(keys_named, "FB-UI-06: the tooltips name the keys, and N and P only where they are") {
    bench b;
    const auto keys = [&](std::wstring_view name) {
        for (part* const one : b.f.parts())
            for (int i = 0; i < one->stops(); ++i)
                if (const spoken s = one->told(i); s.name == name) return s.keys;
        return std::wstring(L"none");
    };
    CHECK(keys(L"Pause") == L"Space" && keys(L"Next") == L"");
    b.f.show_now_playing(true), b.settle();
    CHECK(keys(L"Pause") == L"Space" && keys(L"Next") == L"N" && keys(L"Previous") == L"P");
}