#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace segno {

struct menu_item;
using menu = std::vector<menu_item>; // empty: there is none

// One line of a menu, which ui/menu_view.h draws and window/popup_menu.h shows (FB-UI-05). `run` holds what the user saw when the menu
// opened, never a page: the page can be gone when it is called.
struct menu_item {
    std::wstring words; // empty: a line between two groups
    std::function<void()> run; // empty: it cannot be chosen now, or it has `more`
    std::wstring keys; // that do the same
    bool checked = false;
    menu more; // opens at its side
    wchar_t sign = 0; // before the words
    std::vector<uint32_t> picture; // in the sign's place: a square, as service::cover() gives it
    std::wstring about; // whom or what it is for, in the place of the keys
    bool can_be_used() const { return run || !more.empty(); }
};

} // namespace segno
