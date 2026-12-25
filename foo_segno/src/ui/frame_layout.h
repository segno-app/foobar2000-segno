#pragma once

#include "draw/d2d.h"

#include <array>
#include <span>
#include <vector>

namespace segno {

// Where everything stands. Only sums, no state: the same numbers give the same places.

// The queue's width (FB-UI-04): as chosen, as far as the page keeps its least width. chosen: what the user dragged it to, 0 for the usual width.
float queue_width(float chosen, float panel_width);

struct frame_layout {
    rect top_bar, page, queue, queue_edge, player_bar;
    rect overlay;           // Now Playing and the sign-in page: all below the top bar
    bool queue_over = false; // the queue lies over the page instead of beside it
};
// queue_open: 0 to 1, for the queue's way in and out.
frame_layout lay_out(float w, float h, float queue_wide, float queue_open);

// The bar at the top. The places at the right are in the order of `tool`; search is empty when there is no room for it. dj_words: how much
// wider the DJ's button is, which moves what stands left of it.
enum class tool { menu, dj, queues, show_queue, count };
struct bar_layout {
    rect lead; // Back, or closing Now Playing
    std::vector<rect> sections;
    rect search{};
    std::array<rect, static_cast<size_t>(tool::count)> tools;
};
bar_layout lay_out_bar(const rect& area, std::span<const float> section_words, float dj_words = 0);

} // namespace segno
