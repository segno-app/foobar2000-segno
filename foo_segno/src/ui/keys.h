#pragma once

#include "ui/part.h"

namespace segno {

inline bool held(int key) { return GetKeyState(key) < 0; }
// Windows sends AltGr as Ctrl and the right Alt. What it writes, like @ on a German keyboard's Q, is a letter and never a shortcut.
inline bool alt_gr() { return held(VK_RMENU) && held(VK_CONTROL); }
inline key_press key_now(WPARAM code) { return {static_cast<unsigned>(code), held(VK_CONTROL), held(VK_MENU), held(VK_SHIFT)}; }

} // namespace segno
