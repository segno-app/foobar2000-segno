#pragma once

#include "draw/painter.h"

namespace segno {

// The ground of Now Playing: one colour with the shadow of its large cover, as a picture of the whole panel. Painted once, then only
// copied, so the shadow costs nothing while the cover stands still. Being a picture, a strip of it can cover the end of a list anywhere
// on the panel (painter::ground_strip).
//
// UI thread only; belongs to the frame.
class ground {
public:
    // Paints it again when the size, the colours or the graphics device are not those of the last time, and makes the painter
    // stand on it. Between BeginDraw and EndDraw.
    void lay(painter& p, const paints& c, float w, float h, const rect& cover);

private:
    void paint(painter& p, float w, float h) const;
    void paint_noise(ID2D1DeviceContext* dc, const rect& where) const;
    void make_noise(ID2D1DeviceContext* dc);

    ComPtr<ID2D1Bitmap1> m_picture, m_noise;
    colour m_ground, m_shade;
    rect m_cover{};
    unsigned m_device = 0;
};

// The ground of what lies over the page: a flyout, a dialog, a notice.
void draw_over(painter& p, const paints& c, const rect& r, float corner);

} // namespace segno
