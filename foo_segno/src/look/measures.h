#pragma once

// Every measure of the frame, in logical pixels, and the pauses that belong to them. Colours are in colours.cpp.
namespace segno::measure {

// The bar at the top
constexpr float bar = 48;
constexpr float bar_side = 22;    // from the panel's edge to the first and the last button
constexpr float button = 36;
constexpr float button_gap = 4;
constexpr float sign = 16;        // icons
constexpr float sign_back = 14;
constexpr float sections_gap = 8; // between Back and the sections
constexpr float section_side = 14; // left and right of a section's word
constexpr float mark_width = 16, mark_height = 3, mark_up = 1; // the short bar under the section that is shown
constexpr float search_width = 240, search_least = 100, search_height = 32, search_gap = 24;

// The page
constexpr float margin = 32;
constexpr float page_top = 16;   // from the bar to the page's first line
constexpr float page_shift = 16; // a new page comes from this far beside its place
constexpr float title_line = 36;

// The queue
constexpr float queue = 340, queue_least = 260, queue_most = 480;
constexpr float queue_share = 0.45f;   // of the panel, at most
constexpr float queue_over = 1100;     // in a narrower panel the queue lies over the page (REQ-QUE-01)
constexpr float queue_edge = 8;        // what can be dragged; invisible
constexpr float queue_edge_step = 16;  // one press of an arrow key
constexpr float queue_edge_slack = 3;  // a click may shake this much without being a drag
constexpr float queue_edge_rest = 0.15f; // seconds until the edge shows its line
constexpr float queue_corner = 8;
constexpr float queue_side = 24, queue_top = 18, queue_title_line = 28;

// The player bar
constexpr float player = 64;
constexpr float player_cover = 40;

// Shapes
constexpr float corner = 4;       // buttons and plates
constexpr float focus_line = 2;   // the frame round what has the keyboard

// What scrolls
constexpr float scroll_strip = 34;       // where a list fades at its end
constexpr float scroll_strip_grows = 30; // the strip is full when this much of the content is beyond it
constexpr float scroll_notch = 120;      // one notch of the wheel
constexpr float scroll_bar_reach = 16;   // the scroll bar's place, right of what scrolls
constexpr float scroll_bar_width = 4, scroll_bar_least = 36;
constexpr float scroll_bar_rest = 1.2f;  // seconds that it stays after the last movement

// The corners of a cover this wide (design guide §4).
constexpr float cover_corner(float side) { return side < 48 ? 4.f : side < 120 ? 6.f : 8.f; }

// The light behind the page, as parts of the panel's size, and where the ground is flat again at the top and the foot.
constexpr float glow_x = 0.34f, glow_y = 0.44f, glow_wide = 0.62f, glow_high = 0.74f;
constexpr float ground_top = 228, ground_foot = 420;

} // namespace segno::measure
