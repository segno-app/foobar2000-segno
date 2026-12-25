#pragma once

#include "look/colours.h"

namespace segno {

// Gives the caption of the window that holds the panel the page's ground colour, so that both are one surface (Windows 11). Only a
// panel that is shown and fills that window from side to side can wish for it. With several such panels in one window the highest
// one gets its wish, and without any the caption is as it was before.
//
// UI thread only; belongs to panel_window.
class caption {
public:
    explicit caption(HWND panel) : m_panel(panel) {}
    ~caption() { hide(); }
    caption(const caption&) = delete;
    caption& operator=(const caption&) = delete;

    void show(const caption_colours& c); // at every frame
    void hide();

private:
    static void settle(HWND window);

    const HWND m_panel;
    HWND m_window = nullptr; // the one whose caption this panel wishes to colour
    caption_colours m_wish{};
};

} // namespace segno
