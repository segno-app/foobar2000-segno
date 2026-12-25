#include "ui/focus_order.h"

namespace segno {

std::optional<focus_place> next_focus(std::span<const int> stops, std::optional<focus_place> from, bool back) {
    const int parts = static_cast<int>(stops.size());
    if (!parts) return {};
    focus_place at = from.value_or(back ? focus_place{parts - 1, stops.back()} : focus_place{0, -1});
    at.stop += back ? -1 : 1;
    while (at.stop < 0 || at.stop >= stops[at.part]) {
        at.part += back ? -1 : 1;
        if (at.part < 0 || at.part >= parts) return {};
        at.stop = back ? stops[at.part] - 1 : 0;
    }
    return at;
}

} // namespace segno
