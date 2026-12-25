#pragma once

#include "draw/d2d.h"
#include "look/colours.h"

#include <array>
#include <string_view>

namespace segno {

// The kinds of text in use. Sizes are in painter.cpp.
enum class type { body, strong, queue_title, page_title, count };

// Draws text, icons and shapes into whatever Direct2D context it is given: the window's, or a picture in memory in the tests.
//
// UI thread only. Lives as long as the panel's window. Fonts do not depend on the graphics device and stay; what does is made
// again when use() gets another context.
class painter {
public:
    painter();

    // The context for the next drawing; null lets go of the last one, which a window needs before it can get a new surface.
    void use(ID2D1DeviceContext* dc);
    ID2D1DeviceContext* dc() const { return m_dc.Get(); }
    // Another number means another graphics device: pictures made for the one before cannot be drawn any more.
    unsigned device() const { return m_device; }
    // How many device pixels a logical one has.
    float scale() const;

    // Until the returned object goes, everything is drawn moved and fainter. It costs nothing: no layer is involved.
    class moved {
    public:
        moved(painter& p, float opacity, float dx, float dy);
        ~moved();
        moved(const moved&) = delete;
        moved& operator=(const moved&) = delete;

    private:
        painter& m_p;
        float m_opacity;
        D2D1_MATRIX_3X2_F m_place{};
    };

    void box(const rect& r, float corner, const colour& c);
    // A line inside the box's edge.
    void edge(const rect& r, float corner, float thick, const colour& c);
    // One device pixel, but at least half a logical one.
    float hairline() const { return std::max(0.5f, 1 / scale()); }
    // One line of text, cut with dots, in the vertical middle.
    void text(type t, std::wstring_view s, const rect& r, const colour& c, bool centred = false);
    float text_width(type t, std::wstring_view s) const;
    void icon(wchar_t sign, point middle, float size, const colour& c);
    // A square picture that fills the box, with round corners.
    void picture(ID2D1Bitmap1* bits, const rect& r, float corner);

    // The picture of the ground (ground.h) that everything after this stands on.
    void stand_on(ID2D1Bitmap1* ground);
    void ground(const rect& r);
    void ground_circle(point middle, float radius);
    // Paints the ground over the content, full at `full` and clear at `clear`: so a list fades at its end. An opacity layer over
    // the whole list looks the same and costs twice the frame on a small graphics chip (FB-Q-02).
    void ground_strip(float left, float right, float full, float clear, float strength);

private:
    ID2D1SolidColorBrush* ink(const colour& c);
    IDWriteTextFormat* sign_format(float size);

    ComPtr<ID2D1Factory1> m_factory; // the context's own
    ComPtr<IDWriteFactory3> m_write;
    std::array<ComPtr<IDWriteTextFormat>, static_cast<size_t>(type::count)> m_formats;
    ComPtr<IDWriteTextFormat> m_sign;
    float m_sign_size = 0;
    const wchar_t* m_signs = nullptr; // the icon font

    ComPtr<ID2D1DeviceContext> m_dc;
    ComPtr<ID2D1SolidColorBrush> m_ink;
    ComPtr<ID2D1BitmapBrush1> m_picture, m_ground;
    unsigned m_device = 0;
    float m_opacity = 1;
};

} // namespace segno
