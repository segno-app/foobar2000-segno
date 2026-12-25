#pragma once

#include <functional>
#include <string>
#include <vector>

namespace segno {

struct menu_item;
using menu = std::vector<menu_item>; // empty: there is none

// One line of a menu, which Windows shows (window/popup_menu.h, FB-UI-05). `run` holds what the user saw when the menu opened, never a
// page: the page can be gone when it is called.
struct menu_item {
    std::wstring words; // empty: a line between two groups
    std::function<void()> run;
    std::wstring keys; // that do the same
    bool checked = false;
    menu more; // opens at its side
};

} // namespace segno
