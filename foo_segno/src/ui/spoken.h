#pragma once

#include "draw/d2d.h"

#include <optional>
#include <string>

namespace segno {

// What a screen reader is told of one thing that can be used, or of one row of a list (FB-UI-06). The parts fill it in, and
// window/automation.h hands it on to Windows.
struct spoken {
    enum class role { none, button, toggle, fold, tab, link, slider, list, row, item, submenu, field }; // field: Windows' own, which speaks for itself
    role is = role::none;
    // What it acts on, where that can become another one at the same place: a song, a device, an album. Else empty. A screen reader that
    // still holds the one before must not use this one.
    std::string id;
    std::wstring name;          // with what belongs to it, as facts::joined() makes it
    std::wstring keys;          // that do the same
    rect at{};                  // empty: not in sight
    bool on = true;             // off: it cannot be used now
    std::optional<bool> chosen; // a toggle is on, a fold or submenu is open, this tab or row is chosen, an item has its check
    int place = 0, of = 0;      // "3 of 5"; 0: it does not say
    int rows = 0, row = -1;     // of a list; the row that has the keyboard
    std::wstring value;         // of a slider, in words
    double least = 0, now = 0, most = 0, step = 0;
    bool is_told() const { return is != role::none && is != role::field; }
};

// Words that are no stop: what went wrong, or what was done. They are read out when they come.
struct said_words {
    std::wstring words;
    int time = 0; // more than before: the same words once more
    bool operator==(const said_words&) const = default;
};

} // namespace segno