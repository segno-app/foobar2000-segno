#include "bench.h"
#include "ui/album_view.h"
#include "ui/playing.h"

using namespace segno;

namespace {

constexpr std::time_t noon = 1797940800; // 22 December 2026
constexpr int64_t three_days_ago = (noon - 3 * 86400) * int64_t{1000};

} // namespace

TEST(stopped_words, "REQ-BRW-04, design guide §8: where an album was left is the device's sign and the time; without the device the time alone, without the time the device's name, without both nothing") {
    live l;
    l.devices = {{.id = "own", .name = L"Studio", .here = true}, {.id = "laptop", .name = L"Work laptop"}};
    const wchar_t laptop = device_sign(device_kind::laptop);
    const auto is = [&](const album::resume_at& at, const wchar_t* value, wchar_t sign, const wchar_t* whose) {
        const auto f = segno::stopped_fact(at, l, noon);
        return f.value == value && f.sign == sign && f.whose == whose;
    };
    CHECK(is({1, 0, three_days_ago, device_kind::laptop, "laptop", L"Work laptop"}, L"3 days ago", laptop, L"Work laptop"));
    CHECK(is({1, 0, three_days_ago, {}, "laptop", L"Work laptop"}, L"3 days ago", 0, L""));
    CHECK(is({1, 0, 0, device_kind::laptop, "laptop", L"Work laptop"}, L"Work laptop", laptop, L""));
    CHECK(is({1, 0, 0, {}, "", L""}, L"", 0, L""));
    CHECK(is({1, 0, noon * int64_t{1000}, device_kind::laptop, "own", L"Studio"}, L"Just now", laptop, L"This PC"));
}

TEST(stopped_row, "REQ-BRW-04, design guide §8: the row has the time, its sign the device's name as tooltip, and a screen reader says both; it goes when the album plays, and the time is kept up to date") {
    bench b;
    const album left = *std::ranges::find_if(b.segno.all, [](const album& a) { return left_in(a) > 0; });
    album_view page(b.f.tools(), left);
    b.settle();
    page.place({0, 0, 1300, 800});
    const auto told = [&] { return page.told(page.stops() - 1); };
    CHECK(told().name.starts_with(L"Details · Stopped, 3 days ago, Work laptop · "));

    std::vector<float> with_tip;
    const rect head = told().at;
    for (float x = head.left; x < head.right; x += 2) {
        page.hover(point{x, head.bottom + 8 + measure::details_row / 2});
        if (const hint h = page.tip(); !h.words.empty()) CHECK(h.words == L"Work laptop"), with_tip.push_back(x);
    }
    CHECK(with_tip.size() == 7 && with_tip.front() >= head.left + 8 + measure::details_label_narrow); // the sign, 14 wide

    // Nobody tells the page of this, so it is seen only when the minute is over.
    CHECK(page.step({30, true}) <= 30);
    b.segno.now.devices.push_back({.id = "laptop", .here = true});
    page.step({29, true});
    CHECK(told().name.find(L"Work laptop") != std::wstring::npos);
    page.step({2, true});
    CHECK(told().name.find(L"ago, This PC") != std::wstring::npos);

    b.segno.play(service::album_id{left.id}, 0, 0);
    page.changed(change::live);
    CHECK(told().name.find(L"Stopped") == std::wstring::npos && page.step(at_once) == never);
}
