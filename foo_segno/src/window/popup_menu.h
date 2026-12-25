#pragma once

#include "ui/menu.h"

#include <windows.h>

namespace segno {

// Shows a menu of Windows' own at a place on the screen, dark or light as the page is, and does what is chosen. It returns once the menu
// has gone; messages come in meanwhile, so whoever calls it must bear that its window goes.
//
// UI thread only.
void show_menu(HWND owner, POINT at, const menu& m, bool dark);

// The menu as Windows has it, with the entries that can be chosen, by their number from 1 on. Whoever makes it destroys it.
HMENU make_menu(const menu& m, std::vector<const menu_item*>& choices);

} // namespace segno
