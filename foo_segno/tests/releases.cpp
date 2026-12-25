#include "bench.h"
#include "look/measures.h"
#include "ui/album_view.h"
#include "ui/artist_view.h"
#include "ui/discography.h"
#include "ui/playing.h"

using namespace segno;

namespace {

album release_of(const char* id, const wchar_t* name, int year, int minutes = 40) {
    album a;
    a.id = id, a.name = name, a.year = a.original_year = year, a.duration = int64_t{minutes} * 60000, a.artist_name = L"Tessel";
    return a;
}

// The oldest first, as Segno gives them.
struct shelf_bench : bench {
    std::vector<std::string> done;
    bool by_year = false;
    page_tools with = tools_of();
    page_tools tools_of() {
        page_tools t = f.tools();
        t.by_year = [this] { return by_year; };
        return t;
    }
    discography d{with, {.open = [this](const album& a) { done.push_back("open " + a.id); }, .play = [this](const album& a) { done.push_back("play " + a.id); }, .menu_of = [](const album&) { return menu{{.words = L"One", .run = [] {}}}; }}};
    shelf_bench() {
        d.show({release_of("first", L"First", 2001), release_of("small", L"Small", 2003), release_of("none", L"Without a Year", 0, 0), release_of("last", L"Last", 2010), release_of("guest", L"Guest", 2012)},
            {release::albums, release::eps, release::albums, release::albums, release::appears_on});
        d.place({0, 0, 600, 300});
        d.step(at_once);
    }
    // The rows are the last stop.
    std::vector<std::wstring> rows() {
        std::vector<std::wstring> all;
        const int stop = d.stops() - 1;
        for (int i = 0; i < d.told(stop).rows; ++i) all.push_back(d.told(stop, i).name);
        return all;
    }
};

} // namespace

TEST(release_sections, "REQ-BRW-05: an artist's albums stand in sections with their counts, the empty ones are left out, the oldest first; one click turns that round, and it is remembered") {
    shelf_bench b;
    using lines = std::vector<std::wstring>;
    CHECK(b.rows() == (lines{L"Albums · 3", L"First · 2001 · 40m", L"Without a Year", L"Last · 2010 · 40m", L"EPs · 1", L"Small · 2003 · 40m", L"Appears on · 1", L"Guest · 2012 · Tessel · 40m"}));
    CHECK(b.d.told(0).name == L"Order: Oldest first");
    b.d.focus(0), b.d.key({VK_RETURN}), b.d.step(at_once);
    CHECK(b.d.told(0).name == L"Order: Newest first" && b.remembered.newest_first);
    CHECK(b.rows() == (lines{L"Albums · 3", L"Last · 2010 · 40m", L"Without a Year", L"First · 2001 · 40m", L"EPs · 1", L"Small · 2003 · 40m", L"Appears on · 1", L"Guest · 2012 · Tessel · 40m"}));
    b.d.show({release_of("first", L"First", 2001)}, {release::live});
    CHECK(b.d.stops() == 1 && b.rows() == (lines{L"Live · 1", L"First · 2001 · 40m"})); // one album has no order
    b.d.show({}, {});
    CHECK(b.d.stops() == 0);
}

TEST(release_by_year, "REQ-BRW-05, FB-UI-12: with the setting an artist's albums are one list by year, and each one says its kind") {
    shelf_bench b;
    b.by_year = true;
    b.d.show({release_of("first", L"First", 2001), release_of("last", L"Last", 2010), release_of("small", L"Small", 2003), release_of("guest", L"Guest", 2002)}, {release::albums, release::albums, release::eps, release::appears_on});
    using lines = std::vector<std::wstring>;
    CHECK(b.rows() == (lines{L"Releases · 4", L"First · 2001 · 40m", L"Guest · 2002 · Tessel · 40m · Appears on", L"Small · 2003 · 40m · EP", L"Last · 2010 · 40m"}));
    b.d.focus(0), b.d.key({VK_RETURN});
    CHECK(b.rows()[1] == L"Last · 2010 · 40m" && b.rows()[4] == L"First · 2001 · 40m");
    b.d.show({release_of("first", L"First", 2001), release_of("a", L"A", 2002), release_of("b", L"B", 2003)}, {release::albums, release::appears_on, release::appears_on});
    CHECK(b.d.stops() == 1); // one of the artist's own has no order
}

TEST(release_keys, "FB-UI-06: the arrow keys go from album to album over the headings, Enter opens one, and it stays the chosen one in the other order") {
    shelf_bench b;
    const auto chosen = [&] { return b.d.told(1, b.d.told(1).row).name.substr(0, 5); };
    b.d.focus(1);
    CHECK(chosen() == L"First" && b.d.key({VK_UP}) && chosen() == L"First");
    for (int i = 0; i < 3; ++i) b.d.key({VK_DOWN});
    CHECK(chosen() == L"Small");
    b.d.step(at_once);
    CHECK(b.d.focus_place().bottom <= 300); // it has scrolled there
    b.d.key({VK_RETURN});
    CHECK(b.done == std::vector<std::string>{"open small"});
    CHECK(b.d.key({VK_END}) && chosen() == L"Guest" && b.d.key({VK_HOME}) && chosen() == L"First");
    b.d.use(0), b.d.step(at_once);
    CHECK(chosen() == L"First" && b.d.told(1).row == 3);
    CHECK(!b.d.told(1, 0).on && b.d.told(1, 1).on);
}

TEST(release_mouse, "REQ-BRW-05, design guide §4: a click on a row opens the album, one on ▶ of its cover plays it, and a heading does nothing") {
    shelf_bench b;
    const auto click = [&](point at) { b.d.hover(at), b.d.step(at_once), b.d.press(at, {}), b.d.release(at); };
    const rect row = b.d.told(1, 1).at, head = b.d.told(1, 0).at;
    click(centre(row));
    CHECK(b.done == std::vector<std::string>{"open first"});
    click({row.left + measure::plate_out + 10, centre(head).y});
    CHECK(b.done.size() == 1);
    click({row.left + measure::plate_out + measure::release_year + measure::release_gap + measure::release_cover / 2, centre(row).y});
    CHECK(b.done.size() == 2 && b.done.back() == "play first");
    CHECK(!b.d.menu_at(centre(row)).empty() && b.d.menu_at(centre(head)).empty());
}

TEST(artist_stays, "REQ-BRW-05: on an artist's page the name, the buttons and the picture stay while the albums scroll, with the wheel and the keys from everywhere") {
    bench b({}, true, 1300, 860);
    const album& known = *std::ranges::find(b.segno.all, std::string("a-19"), &album::id);
    b.f.tools().open(std::make_unique<artist_view>(b.f.tools(), known.by.front().artist_id, known.artist_name));
    b.settle();
    part& page = *b.f.parts()[3];
    page.place({0, 0, 900, 340});
    const auto tops = [&] {
        std::vector<float> all;
        for (int i = 0; i < page.stops(); ++i) all.push_back(page.told(i).at.top);
        return all;
    };
    const auto list = [&] {
        for (int i = 0; i < page.stops(); ++i)
            if (page.told(i).is == spoken::role::list) return i;
        return -1;
    };
    const float play = page.told(0).at.top;
    const int at = list();
    const auto row = [&] { return page.told(at, 1).at.top; };
    CHECK(at >= 0);
    const float before = row();
    page.hover(point{60, 100}), page.wheel(-1), page.step(at_once); // over the picture
    CHECK(row() != before && page.told(0).at.top == play);
    page.wheel(9), page.step(at_once);
    CHECK(row() == before);
    page.focus(0);
    CHECK(page.key({VK_NEXT})), page.step(at_once);
    CHECK(row() != before && page.told(0).at.top == play);
}

TEST(artist_facts_told, "REQ-BRW-05: the facts of an artist stand under the picture, and what Segno does not say is left out") {
    bench b;
    const album& known = b.segno.all[0];
    artist_view page(b.f.tools(), known.by.front().artist_id, known.artist_name);
    b.settle();
    page.place({0, 0, 1300, 800});
    const spoken told = page.told(page.stops() - 1);
    CHECK(told.is == spoken::role::fold && told.name.find(L"Genres ") != std::wstring::npos && told.name.find(L"Songs ") != std::wstring::npos);
    details d(b.f.tools());
    d.show({{L"Genres", L""}, {L"Songs", L"12"}, {L"Plays", L""}}, {});
    d.lay(0, 0, 300);
    CHECK(d.told(0).name == L"Details · Songs 12");
    d.show({{L"Genres", L""}}, {});
    CHECK(d.stops() == 0 && d.lay(0, 0, 300) == 0);
    CHECK(plays_line(0, 0).empty() && plays_line(12, 0) == L"12" && plays_line(12, std::time(nullptr) * 1000) == L"12 · last today");
}

TEST(setting_shown, "FB-UI-12: the setting for one list by year applies to the page that is shown at once") {
    stand_in segno;
    painter p;
    auto box = std::make_shared<post_box>([] {});
    bool by_year = false;
    frame f(p, segno, box, {.by_year = [&] { return by_year; }});
    f.resize(1400, 900);
    const auto settle = [&] {
        for (int i = 0; i < 5; ++i) segno.pass(0.03), box->deliver(), f.step(at_once);
    };
    const album& known = segno.all.front();
    f.tools().open(std::make_unique<artist_view>(f.tools(), known.by.front().artist_id, known.artist_name));
    settle();
    const auto first = [&] {
        for (part* one : f.parts())
            for (int i = 0; i < one->stops(); ++i)
                if (const spoken s = one->told(i); s.is == spoken::role::list && s.name == L"Albums") return one->told(i, 0).name;
        return std::wstring();
    };
    CHECK(first().starts_with(L"Albums"));
    by_year = true;
    f.windows_colours_changed(), settle();
    CHECK(first().starts_with(L"Releases"));
}
