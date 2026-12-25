#include "bench.h"
#include "sheet.h"
#include "ui/albums_page.h"
#include "ui/artists_page.h"

using namespace segno;

namespace {

// A page whose list comes in two answers, the second one a second later.
template <class P>
struct long_list {
    bench b;
    std::unique_ptr<P> page;
    explicit long_list(stand_in::mood rest = stand_in::mood::answers) {
        b.segno.beginning = 5, b.segno.rest_later = 1, b.segno.rest = rest, b.segno.recent = stand_in::mood::fails;
        page = std::make_unique<P>(b.f.tools());
        page->place({0, 0, 900, 540});
        b.settle();
    }
    int rows() {
        int most = 0;
        for (int i = 0; i < page->stops(); ++i) most = std::max(most, page->told(i).rows);
        return most;
    }
    std::wstring said() {
        std::vector<said_words> all;
        page->said(all);
        return all.empty() ? L"" : all.front().words;
    }
    // Whether a number stands there.
    bool number_in(int left, int right, int top, int bottom) {
        sheet s(900, 540);
        b.p.use(s.dc.Get());
        const auto c = neutral_paints(false);
        s.draw([&] { b.p.stand_on(c.ground), b.p.ground(page->area()), page->draw(b.p, c); });
        b.p.use(nullptr);
        for (int x = left; x < right; ++x)
            for (int y = top; y < bottom; ++y)
                if (s.red(x, y) > s.red(right, y) + 40) return true;
        return false;
    }
    void rest() { b.pass(1), b.settle(); }
};

} // namespace

TEST(artists_beginning, "FB-UI-13: while only the beginning of a long list is there, it is shown without a number; when the rest does not come, the page says so and asks again") {
    long_list<artists_page> a;
    const auto number = [&] { return a.number_in(104, 160, 16, 48); }; // beside "All artists"
    CHECK(a.rows() == 5 && !number());
    a.rest();
    CHECK(a.rows() > 5 && number());

    long_list<artists_page> broken(stand_in::mood::fails);
    CHECK(broken.rows() == 5);
    broken.rest();
    CHECK(broken.rows() == 0 && broken.said().find(L"your artists") != std::wstring::npos && broken.page->stops() == 1);
    broken.b.segno.rest = stand_in::mood::answers;
    broken.page->changed(change::connection), broken.b.settle(), broken.rest();
    CHECK(broken.rows() > 5 && broken.said().empty());
}

TEST(albums_beginning, "REQ-BRW-03: while only the beginning of all albums is there, it is shown without a number; when the rest does not come, the page says so and asks again") {
    long_list<albums_page> a;
    const auto number = [&] { return a.number_in(780, 868, 16, 48); }; // at the right edge
    const auto all = [&] { return a.rows(); };
    CHECK(!number());
    const int first = all();
    a.rest();
    CHECK(all() > first && number());

    long_list<albums_page> broken(stand_in::mood::fails);
    broken.rest();
    CHECK(broken.said().find(L"your albums") != std::wstring::npos);
    broken.b.segno.rest = stand_in::mood::answers;
    broken.page->changed(change::connection), broken.b.settle(), broken.rest();
    CHECK(broken.rows() > 5 && broken.said().empty());
}
