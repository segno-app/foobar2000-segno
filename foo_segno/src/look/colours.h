#pragma once

#include "draw/d2d.h"
#include "draw/spring.h"

#include <cstdint>
#include <optional>

// The one place for colour (AGENTS.md): it says what is painted. Everything else only passes a paint on;
// scripts/check.ps1 refuses a colour written anywhere else but in cover_colours.cpp, which reads them from a cover.
namespace segno {

class colour {
public:
    constexpr colour() = default; // clear
    static constexpr colour from_rgb(uint8_t r, uint8_t g, uint8_t b) { return {r / 255.f, g / 255.f, b / 255.f, 1}; }
    static constexpr colour exactly(const D2D1_COLOR_F& c) { return {c.r, c.g, c.b, 1}; }

    // For Direct2D. opacity is for movement only: what fades in or out.
    constexpr D2D1_COLOR_F d2d(float opacity = 1) const { return {r, g, b, a * opacity}; }
    bool operator==(const colour&) const = default;

private:
    friend struct mixer; // colours.cpp
    constexpr colour(float r, float g, float b, float a) : r(r), g(g), b(b), a(a) {}
    float r = 0, g = 0, b = 0, a = 0;
};

// A cover's colours, taken from its pixels (cover_colours.h).
struct cover_palette {
    colour ground, ink, accent;
    bool operator==(const cover_palette&) const = default;
};
extern const cover_palette standard_playing; // Now Playing's before there is a cover

// All that is painted, one value for each job. Only colours may be in here: the fade goes over all of them.
struct paints {
    colour ground;
    colour ink, ink_secondary, ink_faint, ink_button, ink_sign, ink_quiet, ink_off; // sign: Previous and Next; quiet: Shuffle and Repeat, off
    colour accent, accent_text, on_accent; // the accent is for signs and for what is filled; accent_text is the ink but in Now Playing
    colour chosen;                 // the sign of Shuffle and Repeat, on
    colour round, round_pointed, on_round, on_round_line; // the main button and what is on it; line: between the halves of Play
    colour pill, pill_pointed;     // the button beside it; also a main button that cannot be used
    colour volume, volume_rest;
    colour plate, plate_on, row, row_chosen; // under a button: pointed at, on; under a row: pointed at, selected
    colour track, star;            // what has not played yet, and a star not given
    colour pane;                   // laid over the queue
    colour bar, bar_line;          // the player bar
    colour tile, tile_ink, tile_second, tile_edge, tile_dim; // the playing song in it; dim: over its cover, pointed at
    colour grip, scroll_bar;
    colour cover_tile, cover_sign, cover_edge;
    colour shade;                  // under a large cover
    colour mark, mark_ink, mark_track;     // on covers: the plate, its sign, the rest of a ring
    colour play, play_pointed, play_track; // the same for the Play button on a cover
    colour cover_dim;                      // over a whole cover in a row, where a click plays
    colour over, over_row, over_second, over_edge, over_shade, behind; // what lies over the page for a while: a flyout, a dialog; and over all behind a dialog
    colour device, device_edge;            // another device that plays
    colour field, field_edge, field_line, fault; // of a text field
    colour wave_top, wave_foot;
    bool operator==(const paints&) const = default;
};
bool high_contrast();
bool windows_is_light(); // the mode Windows has for apps
// With high contrast on, all give the desktop's own colours (REQ-COL-08).
paints desktop_paints();
paints neutral_paints(bool light);            // FB-UI-02: only covers have colour
paints page_paints(const cover_palette&);     // of an album or artist, made as different as its words need
paints now_playing_paints(const cover_palette&);
void put_tile(paints& on, const std::optional<cover_palette>& playing); // nothing: not known yet
paints on_over(const paints&); // the same for what stands in a flyout, a menu or a dialog

// A text field of Windows' own, which knows no transparency.
struct field_colours {
    COLORREF ground, ink, hint;
    bool operator==(const field_colours&) const = default;
};
field_colours field_of(const paints&);

// What the window's caption gets, to be one surface with the ground. dark: light signs on it.
struct caption_colours {
    COLORREF ground, ink;
    bool dark;
    bool operator==(const caption_colours&) const = default;
};
caption_colours caption_of(const paints&);
COLORREF line_of(const paints&); // round a menu, which Windows draws too

// The colours on screen, and their way to the next ones. A new change starts from what is shown at that moment.
class colour_fade {
public:
    explicit colour_fade(const paints& at) : m_from(at), m_to(at), m_now(at) {}
    void go(const paints& to);
    bool step(passed t); // true while it goes on
    const paints& now() const { return m_now; }
    const paints& to() const { return m_to; }

private:
    paints m_from, m_to, m_now;
    float m_t = 1;
};

} // namespace segno
