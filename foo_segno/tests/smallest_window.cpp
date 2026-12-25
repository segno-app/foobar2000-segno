#include "bench.h"
#include "ui/album_view.h"
#include "ui/artist_view.h"
#include "ui/news.h"
#include "ui/now_playing.h"
#include "ui/playlist_view.h"
#include "ui/search_page.h"

using namespace segno;

namespace {

// The smallest window's panel, with the queue open.
struct smallest : bench {
    smallest() : bench({.queue_open = true}, true, 900, 608, 100) {}
    part& page() { return *f.parts()[3]; }
    // An artist's albums belong to their order's button, which stands in the line of their first heading.
    std::vector<rect> places() {
        std::vector<rect> all;
        for (int i = 0; i < page().stops(); ++i)
            if (rect r = page().told(i).at; width(r) > 0) {
                if (i > 0 && page().told(i - 1).name.starts_with(L"Order: ")) {
                    const rect heading = page().told(i, 0).at, order = page().told(i - 1).at;
                    CHECK(order.top >= heading.top && order.bottom <= heading.bottom && order.right <= heading.right);
                    r.top = heading.bottom;
                }
                all.push_back(r);
            }
        return all;
    }
    template <class P, class... A>
    void open(A... of) { f.tools().open(std::make_unique<P>(f.tools(), std::move(of)...)), settle(); }
    void look_at(const wchar_t* where) {
        const auto all = places();
        bool good = !all.empty();
        for (size_t i = 0; i < all.size(); ++i) {
            good &= all[i].left >= 0 && all[i].right <= 640;
            for (size_t k = 0; k < i; ++k) good &= all[i].left >= all[k].right || all[k].left >= all[i].right || all[i].top >= all[k].bottom || all[k].top >= all[i].bottom;
        }
        if (!good) {
            std::printf("  on: %ls\n", where);
            for (int i = 0; i < page().stops(); ++i) {
                const spoken s = page().told(i);
                std::printf("    %ls  %.0f %.0f %.0f %.0f\n", s.name.c_str(), s.at.left, s.at.top, s.at.right, s.at.bottom);
            }
        }
        CHECK(good);
    }
    album album_named(std::string_view id) const { return *std::ranges::find(segno.all, id, &album::id); }
};

} // namespace

TEST(smallest_pages, "REQ-QUE-01, FB-UI-08: in the smallest window nothing of a page is under the queue, and nothing lies over anything else") {
    smallest b;
    b.look_at(L"Home");
    b.f.open(section::albums), b.settle();
    b.look_at(L"Albums");
    b.open<album_view>(b.album_named("a-red"));
    b.look_at(L"the album that plays");
    b.open<artist_view>(b.segno.all[0].by.front().artist_id, b.segno.all[0].artist_name);
    b.look_at(L"an artist");
    b.open<playlist_view>(b.segno.lists[0]);
    b.look_at(L"a playlist");
    b.open<search_page>(std::wstring(L"e"));
    b.look_at(L"results");
}

TEST(smallest_album, "Design guide §12: without room beside the buttons the stars stand on a line of their own above them, also while the album plays, and Play keeps its words") {
    smallest b;
    const auto unfinished = std::ranges::find_if(b.segno.all, [](const album& a) { return left_in(a) > 0; });
    CHECK(unfinished != b.segno.all.end());
    b.open<album_view>(*unfinished);
    const auto find = [&](std::wstring_view name) {
        for (int i = 0; i < b.page().stops(); ++i)
            if (const spoken s = b.page().told(i); s.name.starts_with(name)) return s.at;
        return rect{};
    };
    const rect play = find(L"Resume song"), stars = find(L"Album rating"), shuffle = find(L"Shuffle");
    CHECK(width(play) > 130 && width(shuffle) > 80 && stars.bottom < play.top && stars.left == play.left);
    b.segno.play(service::album_id{unfinished->id}, 0, 0);
    b.settle();
    CHECK(width(find(L"Pause")) > 80 && find(L"Album rating").top == stars.top && find(L"Pause").top == play.top);
    b.f.resize(1400, 900), b.settle();
    CHECK(find(L"Album rating").top == find(L"Pause").top && find(L"Album rating").left > find(L"Shuffle").right);
}

TEST(news_place, "REQ-SES-07, FB-UI-08: a line stands in the middle of the page beside the queue, in Now Playing over the foot, at the sign-in in the bar, and is never wider than its room") {
    smallest b;
    b.segno.said = L"“The Long Red Hour” will not play on New in the library again";
    b.segno.tell(change::notice), b.settle();
    const auto place = [&] { return b.f.parts().back()->area(); };
    CHECK(near_to(centre(place()).x, 320, 1) && place().right < 640 && place().bottom < 544);
    b.f.show_now_playing(true);
    CHECK(near_to(centre(place()).x, 450, 1) && place().top > 500);
    b.segno.state = connection::signed_out;
    b.segno.tell(change::connection), b.settle();
    CHECK(near_to(centre(place()).x, 450, 1) && place().top >= 0 && place().bottom <= measure::bar);
    news n(b.f.tools());
    n.changed(change::notice);
    n.lay(0, 300, 800);
    CHECK(width(n.area()) == 300 - 2 * measure::news_side && centre(n.area()).x == 150);
}

TEST(search_all_edge, "Show all ends at the page's edge, where the songs' lengths and the last covers end") {
    smallest b;
    search_page page(b.f.tools(), L"e");
    page.place({0, 48, 640, 544});
    b.settle();
    CHECK(page.told(4).name.starts_with(L"Show all") && page.told(4).at.right == 640 - measure::margin + measure::flat_button_side);
}

TEST(list_whole_lines, "Design guide §6: a list that goes to the playing song begins with a whole line") {
    smallest b;
    song_scroll list(b.f.tools(), {measure::song_row, type::row, type::row_strong, type::facts, 32, 56}, {});
    std::vector<song_line> lines;
    for (size_t i = 0; i < 30; ++i) lines.push_back({.title = L"Song", .song_id = std::to_string(i), .index = i});
    list.place({0, 0, 400, 165});
    list.show(lines, 9, 0, true);
    list.press({200, 1}, false);
    CHECK(list.rows().chosen() == 7);
    list.press({200, measure::song_row - 1}, false);
    CHECK(list.rows().chosen() == 7);
}

TEST(waveform_height, "FB-UI-03: Now Playing's waveform is lower in a low window, and the cover gets the room") {
    bench b;
    const auto in = [&](float w, float h) {
        now_playing page(b.f.tools(), {});
        page.place({0, 0, w, h});
        rect cover{}, wave{};
        for (int i = 0; i < page.stops(); ++i) {
            const spoken s = page.told(i);
            if (s.name == L"Close Now Playing" && width(s.at) > 100) cover = s.at;
            if (s.at.bottom == h) wave = s.at;
        }
        return std::pair(height(wave), height(cover));
    };
    CHECK(in(900, 608).first == 48 && in(1200, 768).first == 88 && in(1600, 960).first == 136 && in(1600, 1400).first == 136);
    CHECK(in(1600, 608).second == 608 - measure::playing_top - measure::playing_row - 48);
}
