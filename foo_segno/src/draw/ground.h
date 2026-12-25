#pragma once

#include "draw/painter.h"

namespace segno {

// Where the light in the ground is: an ellipse, fading to nothing at its edge. Without a reach there is none, and the ground is flat.
struct light_place {
    point middle{};
    D2D1_SIZE_F reach{};
    rect shaded{};    // a cover that throws a shadow on the ground; empty: none
    bool foot = true; // it ends above the panel's foot
    bool operator==(const light_place& o) const {
        return middle.x == o.middle.x && middle.y == o.middle.y && reach.width == o.reach.width && reach.height == o.reach.height && foot == o.foot
            && shaded.left == o.shaded.left && shaded.top == o.shaded.top && shaded.right == o.shaded.right && shaded.bottom == o.shaded.bottom;
    }
};
light_place page_light(float w, float h);

// The ground of one set of colours as a picture of the whole panel: painted once, then only copied. Being a picture, a strip of it
// can cover the end of a list anywhere on the panel (painter::ground_strip).
//
// UI thread only; belongs to the frame.
class ground {
public:
    // Paints it again when the size, the colours or the graphics device are not those of the last time, and makes the painter
    // stand on it. Between BeginDraw and EndDraw.
    void lay(painter& p, const paints& c, float w, float h, const light_place& light);

private:
    void paint(ID2D1DeviceContext* dc, float w, float h) const;
    void paint_shadow(ID2D1DeviceContext* dc) const;
    void paint_noise(ID2D1DeviceContext* dc, const rect& where) const;
    void make_noise(ID2D1DeviceContext* dc);

    ComPtr<ID2D1Bitmap1> m_picture, m_noise;
    colour m_ground, m_glow, m_foot, m_shade;
    light_place m_light{};
    unsigned m_device = 0;
};

} // namespace segno
