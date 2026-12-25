#pragma once

#include <optional>
#include <span>

namespace segno {

// One of a part's stops. A stop of -1 is the part as a whole: where a click was.
struct focus_place {
    int part = 0, stop = -1;
    bool operator==(const focus_place&) const = default;
};

// Where Tab goes from here (FB-UI-06). stops: how many each part has, in reading order. from: nothing when the keyboard comes in
// from outside. Nothing comes back when there is no further stop: then the keyboard leaves the panel.
std::optional<focus_place> next_focus(std::span<const int> stops, std::optional<focus_place> from, bool back);

} // namespace segno
