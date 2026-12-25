#include "ui/frame_layout.h"

#include "look/measures.h"

#include <cmath>

namespace segno {

using namespace measure;

float queue_width(float chosen, float panel_width) {
    const float most = std::clamp(std::floor(panel_width * queue_share), queue_least, queue_most);
    return std::clamp(std::round(chosen > 0 ? chosen : queue), queue_least, most);
}

frame_layout lay_out(float w, float h, float queue_wide, float queue_open) {
    frame_layout l;
    const float top = std::min(bar, h), foot = std::max(top, h - player);
    l.top_bar = {0, 0, w, top};
    l.player_bar = {0, foot, w, h};
    l.overlay = {0, top, w, h};
    l.queue_over = w < queue_over;
    const float edge = std::max(0.f, w - queue_wide * queue_open);
    l.queue = {edge, top, edge + queue_wide, foot};
    l.queue_edge = {edge - measure::queue_edge / 2, top, edge + measure::queue_edge / 2, foot};
    l.page = {0, top, l.queue_over ? w : edge, foot};
    return l;
}

bar_layout lay_out_bar(const rect& area, std::span<const float> section_words, float dj_words) {
    bar_layout l;
    const float top = centre(area).y - button / 2;
    float x = area.left + bar_side;
    l.lead = at(x, top, button, button);
    x += button + sections_gap;
    for (const float word : section_words) {
        const float wide = std::ceil(word) + 2 * section_side;
        l.sections.push_back(at(x, top, wide, button));
        x += wide;
    }
    float right = area.right - bar_side;
    for (size_t i = l.tools.size(); i-- > 0;) {
        const float wide = button + (i == static_cast<size_t>(tool::dj) ? dj_words : 0);
        l.tools[i] = at(right - wide, top, wide, button);
        right -= wide + button_gap;
    }
    // In the middle of the panel; when the sides need the room it leaves the middle, and only then it gets narrower.
    const float from = x + search_gap, to = l.tools[0].left - search_gap;
    if (to - from >= search_least) {
        const float wide = std::min(search_width, to - from);
        const float left = std::clamp(centre(area).x - wide / 2, from, to - wide);
        l.search = at(std::round(left), centre(area).y - search_height / 2, wide, search_height);
    }
    return l;
}

} // namespace segno
