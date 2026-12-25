#pragma once

#include "draw/painter.h"

namespace segno {

// A large cover and its shadow as two pictures, to be shown turned: Direct2D turns only pictures in space, not what is drawn. A clear rim
// round the cover keeps its sides smooth.
//
// UI thread only; belongs to the page whose cover it is.
class cover_sheet {
public:
    // Between BeginDraw and EndDraw, outside of every layer and cut. Nothing is painted when all is as it was the last time.
    void make(painter& p, const paints& c, float side, ID2D1Bitmap1* bits, bool generated);
    // Where the cover stands, turned round its upright axis by so many degrees.
    void draw_shade(painter& p, const rect& r, float turn) const;
    void draw(painter& p, const rect& r, float turn) const;

private:
    void draw(painter& p, ID2D1Bitmap1* picture, float around, const rect& r, float turn) const;

    ComPtr<ID2D1Bitmap1> m_cover, m_shade, m_of; // m_of: whose picture it is; null for a missing one
    float m_side = 0, m_scale = 0;
    colour m_edge, m_dark;
    unsigned m_device = 0;
};

} // namespace segno
