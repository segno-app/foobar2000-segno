#include "bench.h"
#include "draw/headline.h"
#include "sheet.h"

using namespace segno;

namespace {

// Now Playing alone, in a panel of any size.
struct playing_bench : bench {
    playing_bench(float w, float h) : bench({}, true, w, h) { f.show_now_playing(true), settle(); }
    part& front() { return *f.parts()[0]; }
    rect find(std::wstring_view name) {
        for (int i = 0; i < front().stops(); ++i)
            if (const spoken s = front().told(i); s.name.starts_with(name)) return s.at;
        return {};
    }
    void title(const wchar_t* words) { segno.now.now->title = words, segno.tell(change::live), settle(); }
    void look() {
        std::vector<spoken> all;
        for (int i = 0; i < front().stops(); ++i)
            if (const spoken s = front().told(i); width(s.at) > 0) all.push_back(s);
        const rect& panel = front().area();
        for (size_t i = 0; i < all.size(); ++i) {
            const rect& a = all[i].at;
            bool good = a.left >= 0 && a.top >= 0 && a.right <= panel.right && a.bottom <= panel.bottom;
            for (size_t k = 0; k < i; ++k) good &= a.left >= all[k].at.right || all[k].at.left >= a.right || a.top >= all[k].at.bottom || all[k].at.top >= a.bottom;
            if (!good) std::printf("  at %.0f x %.0f: %ls  %.0f %.0f %.0f %.0f\n", panel.right, panel.bottom, all[i].name.c_str(), a.left, a.top, a.right, a.bottom);
            CHECK(good);
        }
    }
};
constexpr const wchar_t* long_title = L"Concerto for Two Kitchens and a Borrowed Piano in D Minor: II. Adagio (Live at the Old Harbour)";

} // namespace

TEST(title_fits, "FB-UI-03: a title is as large as its line allows, a longer one stands smaller on two lines and ends in dots, and its tooltip has all of it") {
    painter p;
    headline h;
    const headline::sizes wide{52, 34, 30};
    h.fit(p, L"Copper Sky", 560, wide);
    CHECK(h.size() == 52 && h.lines() == 1 && h.high() == 70);
    h.fit(p, L"The Neighbour’s Bees Come Over", 560, wide);
    CHECK(h.size() < 52 && h.size() >= 34 && h.lines() == 1);
    h.fit(p, long_title, 560, wide);
    CHECK(h.size() == 30 && h.lines() == 2 && h.high() == 80);
    h.fit(p, long_title, 400, {44, 28});
    CHECK(h.size() == 28 && h.lines() == 1);
    sheet s(600, 100);
    p.use(s.dc.Get());
    p.look_at(point{100, 20});
    s.draw([&] { h.draw(p, {10, 10}, colour()); });
    CHECK(p.cut_text() == long_title);
    h.fit(p, L"Donaudampfschifffahrtsgesellschaftskapitänsmützenband", 480, wide); // one word that no line has room for
    s.draw([&] { h.draw(p, {10, 10}, standard_playing.ink); });
    CHECK(h.lines() == 2);
    int second = 0;
    for (int x = 10; x < 490; ++x) second += s.red(x, 10 + 40 + 22) > 0;
    CHECK(second > 100);
    h.fit(p, L"Salt Road", 400, {44, 28});
    p.look_at(point{100, 20});
    s.draw([&] { h.draw(p, {10, 10}, colour()); });
    CHECK(p.cut_text().empty());
}

TEST(playing_places, "FB-UI-03, FB-UI-08: in Now Playing nothing lies over anything else, from the smallest window on, whoever plays and wherever") {
    for (const auto& [w, h] : {std::pair{900.f, 608.f}, {1199.f, 700.f}, {1200.f, 608.f}, {1400.f, 900.f}, {1600.f, 968.f}, {2560.f, 1400.f}, {760.f, 700.f}}) {
        playing_bench b(w, h);
        b.look();
        b.title(long_title), b.look();
        b.segno.play_on("phone"), b.settle(), b.look();
        b.segno.play_dj("liked"), b.settle(), b.look();
        b.segno.play_on("here"), b.settle(), b.look();
    }
}

TEST(playing_one_row, "FB-UI-03: the tools stand in the row of Play and end with the list, there is no button for the queue, and the DJ's name shows from 1200 on") {
    playing_bench b(1400, 900);
    const float play = centre(b.find(L"Pause")).y;
    for (const wchar_t* one : {L"Shuffle", L"Play on", L"Volume", L"Menu", L"DJ", L"Queues"}) CHECK(centre(b.find(one)).y == play);
    const auto ends_with_list = [&] { return centre(b.find(L"Queues")).x + measure::sign / 2 == b.find(L"Songs").right - measure::plate_out; };
    CHECK(ends_with_list() && centre(b.find(L"Pause")).x == 700 && b.find(L"Menu").left > b.find(L"Volume").right && b.find(L"Close").left == measure::bar_side);
    CHECK(b.front().told(b.front().stops() - 2).name == L"Queues"); // after it there is only the waveform
    b.segno.play_dj("liked"), b.settle();
    CHECK(width(b.find(L"DJ")) > measure::button && ends_with_list());
    b.f.resize(1199, 900), b.settle();
    CHECK(width(b.find(L"DJ")) == measure::playing_tool_narrow && ends_with_list());
}

TEST(playing_list_stays, "FB-UI-03: the list in Now Playing begins at the same height, however long the title is") {
    for (const float w : {900.f, 1400.f}) {
        playing_bench b(w, 700);
        b.title(L"Rain");
        const float top = b.find(L"Songs").top, artist = b.front().told(2).at.top;
        b.title(long_title);
        CHECK(b.find(L"Songs").top == top && b.front().told(2).at.top != artist && b.front().told(3).at.bottom < top);
    }
}

TEST(playing_flyouts_up, "FB-UI-03: what opens at a button of Now Playing's row opens above it") {
    playing_bench b(1400, 900);
    for (const wchar_t* one : {L"DJ", L"Queues", L"Play on"}) {
        const rect from = b.find(one);
        b.click(centre(from)), b.settle();
        CHECK(b.front().stops() > 0 && b.front().told(0).at.bottom < from.top);
        b.f.key({VK_ESCAPE});
        CHECK(b.front().name() == L"Now Playing");
    }
}
