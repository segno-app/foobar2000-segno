#pragma once

#include "draw/painter.h"

namespace segno {

// The ground of one set of colours as a picture of the whole panel: painted once, then only copied. Being a picture, a strip of it
// can cover the end of a list anywhere on the panel (painter::ground_strip).
//
// UI thread only; belongs to the frame.
class ground {
public:
    // Paints it again when the size, the colours or the graphics device are not those of the last time, and makes the painter
    // stand on it. Between BeginDraw and EndDraw.
    void lay(painter& p, const paints& c, float w, float h);

private:
    void paint(ID2D1DeviceContext* dc, float w, float h) const;
    void make_noise(ID2D1DeviceContext* dc);

    ComPtr<ID2D1Bitmap1> m_picture, m_noise;
    colour m_ground, m_glow, m_foot;
    unsigned m_device = 0;
};

} // namespace segno
