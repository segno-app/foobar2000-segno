#pragma once

#include "test.h"
#include "ui/menu.h"

#include <algorithm>
#include <string>

inline std::wstring words_of(const segno::menu& m) {
    std::wstring all;
    for (const auto& item : m) all += (all.empty() ? L"" : L", ") + (item.words.empty() ? L"-" : item.words);
    return all;
}
inline void choose(const segno::menu& m, std::wstring_view words) {
    const auto item = std::ranges::find(m, words, &segno::menu_item::words);
    CHECK(item != m.end() && item->run);
    if (item != m.end() && item->run) item->run();
}
