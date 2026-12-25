#pragma once

#include "ui/part.h"

namespace segno {

// Windows' own tooltip, one for the whole panel. It comes and goes by Windows' own times.
//
// UI thread only; belongs to panel_window. Its window is made with the first words.
class tooltip {
public:
    explicit tooltip(HWND panel) : m_panel(panel) {}
    ~tooltip();
    tooltip(const tooltip&) = delete;
    tooltip& operator=(const tooltip&) = delete;

    void show(const hint& now, float scale); // after each picture; the mouse need not have moved
    void mouse(UINT msg, WPARAM wp, LPARAM lp); // every message of the mouse in the panel

private:
    const HWND m_panel;
    HWND m_window = nullptr;
    std::wstring m_words;
    RECT m_place{};
    LPARAM m_at = 0; // the last place of the mouse
};

} // namespace segno
