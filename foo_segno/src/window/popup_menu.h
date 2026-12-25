#pragma once

#include "look/colours.h"
#include "ui/menu.h"

#include <optional>
#include <vector>

namespace segno {

// Where a menu opens: at a place, such as the pointer, or clear of a button, level with its left edge or in its middle, there also above it.
enum class opens { at, by_left, by_middle, above };

// Shows a menu as the pages look, for the music and for foobar2000's commands (FB-UI-05). Windows' own menus have neither our colours nor
// signs, so it is drawn, in windows of its own that can leave the panel; what Windows' menus do for mouse, keyboard and screen readers
// is done here too. The owner keeps the keyboard focus and is told of the menu as Windows tells it, by WM_ENTERMENULOOP and
// WM_EXITMENULOOP. by_keys: the first entry has the keyboard at once.
//
// It returns once the menu has gone, with what was chosen, which the caller has to do, or with nothing. Messages come in meanwhile, so the
// owner can have gone too; then nothing was chosen.
//
// UI thread only.
std::function<void()> show_menu(HWND owner, const RECT& at, opens how, const menu& m, const paints& colours, bool by_keys);

// Another window has come to the front, in this program or another: an open menu of a window behind it closes. Windows says so by
// itself; the tests say it here, since what they would tell Windows reaches every program.
void front_changed(HWND now);

// ---- Where the windows stand, in pixels of the screen. rooms: where it should fit, the best one first. px: one logical pixel.
using rooms = std::vector<RECT>;
RECT place_menu(SIZE of, const RECT& at, opens how, const rooms& in, float px);
// Beside its entry, on the side where there is room, first where the one before went. left: that is so, and afterwards where it went.
RECT place_beside(SIZE of, const RECT& entry, const RECT& before, bool& left, const rooms& in, float px);

} // namespace segno
