#pragma once

#include "draw/d2d.h"
#include "look/colours.h"

#include <array>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace segno {

// The kinds of text in use. Sizes are in painter.cpp.
enum class type {
    mark, mark_large, minor, facts, body, strong, row, row_strong, shelf_title, title, heading, welcome, album_title, count
};
enum class side { left, middle, right };

// How something stands in space, in degrees: how far back its right side is, and its lower one.
struct tilt {
    float across = 0, down = 0;
};

// Draws text, icons and shapes into whatever Direct2D context it is given: the window's, or a picture in memory in the tests.
//
// UI thread only. Lives as long as the panel's window. Fonts do not depend on the graphics device and stay; what does is made
// again when use() gets another context.
class painter {
    struct arrival { // see reached
        point middle;
        float radius, all;
    };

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

    // Until it goes, everything is drawn in its own place and strength, whole and without a look, whatever stands around it: for a picture that
    // is kept.
    class afresh {
    public:
        explicit afresh(painter& p);
        ~afresh();
        afresh(const afresh&) = delete;
        afresh& operator=(const afresh&) = delete;

    private:
        painter& m_p;
        float m_opacity;
        std::vector<rect> m_cuts;
        std::optional<arrival> m_edge;
        std::optional<point> m_look_at;
        D2D1_MATRIX_3X2_F m_place{};
    };

    // Until it goes, everything is drawn only within a circle. A layer as large as the panel: only while something moves.
    class within_circle {
    public:
        within_circle(painter& p, point middle, float radius);
        ~within_circle();
        within_circle(const within_circle&) = delete;
        within_circle& operator=(const within_circle&) = delete;

    private:
        painter& m_p;
    };

    // Until it goes, what is drawn comes piece by piece as a circle's edge reaches it, from a little nearer to the middle. A piece is one
    // text, sign, box or picture. all: the radius that covers everything. What the edge has not reached costs nothing.
    class reached {
    public:
        reached(painter& p, point middle, float radius, float all) : m_p(p) { p.m_edge = {middle, radius, all}; }
        ~reached() { m_p.m_edge.reset(); }
        reached(const reached&) = delete;
        reached& operator=(const reached&) = delete;

    private:
        painter& m_p;
    };

    void box(const rect& r, float corner, const colour& c);
    // A line inside the box's edge.
    void edge(const rect& r, float corner, float thick, const colour& c);
    // One device pixel, but at least half a logical one.
    float hairline() const { return std::max(0.5f, 1 / scale()); }
    // A line that runs clockwise along a circle, part of the way round (0 to 1), from the top or from another part of the way.
    void ring(point middle, float radius, float thick, float part, const colour& c, float from = 0);
    void disc(point middle, float radius, const colour& c);
    // What a box throws on what is behind it. soft: how wide its edge fades, as in CSS.
    // top_inset: moves the shadow's top edge inward so a cover's shadow stays clear of bars above it.
    void shadow(const rect& r, float corner, float down, float soft, const colour& c, float top_inset = 0);
    // A sign made of curves: a point, and three for each curve (cubic), moved to `to`. thick: its line; 0: filled.
    void sign(std::span<const point> curve, point to, float thick, const colour& c);
    // Boxes in one colour that changes from top to foot.
    void boxes(std::span<const rect> all, float corner, const colour& top, const colour& foot);
    // One line of text, cut with dots, in the vertical middle.
    void text(type t, std::wstring_view s, const rect& r, const colour& c, side at = side::left);
    float text_width(type t, std::wstring_view s) const;
    std::vector<std::wstring> lines(type t, std::wstring_view s, float w) const; // a longer text, broken to this width
    // For headline.h: a title of any size, broken to at most so many lines of this height, the last of which ends in dots.
    ComPtr<IDWriteTextLayout> title(std::wstring_view s, float size, float w, float line, int lines) const;
    void text(IDWriteTextLayout* made, std::wstring_view s, const rect& r, const colour& c); // s: what it was made of
    // Which text at this place of the panel does not fit and is cut, for its tooltip: known after the next drawing, else empty.
    void look_at(std::optional<point> place) { m_look_at = place, m_cut_text.clear(); }
    const std::wstring& cut_text() const { return m_cut_text; }
    const rect& cut_place() const { return m_cut_place; }
    void icon(wchar_t sign, point middle, float size, const colour& c);
    // A square picture that fills the box, with round corners. part_of: it is a piece of this box, and only that has the corners.
    void picture(ID2D1Bitmap1* bits, const rect& r, float corner, std::optional<rect> part_of = {});
    void picture(const std::vector<uint32_t>& square, const rect& r); // a small one, made anew each time
    // The part within a circle of a picture of the whole panel, which gets lost in this colour towards the edge as much as pieces do that come.
    void picture_within(ID2D1Bitmap1* bits, point middle, float radius);
    void lost_to(const colour& c, point middle, float radius, float all);
    // What this draws, as a picture of that size. Outside of every layer and cut of Direct2D's.
    ComPtr<ID2D1Bitmap1> painted(float w, float h, float dpi, const std::function<void()>& draw);
    // The same between two frames.
    ComPtr<ID2D1Bitmap1> painted_now(float w, float h, const std::function<void()>& draw);
    // Direct2D keeps the memory of pictures that are gone for the next ones. After large ones it gives it back.
    void give_back_memory();
    // The triangle of Play, or the two bars of Pause; between them, one turns into the other. pause: 0 to 1.
    void play_sign(point middle, float high, float pause, const colour& c);
    // One turned in space round this point. away: how far off the eye is.
    void turned(ID2D1Bitmap1* bits, const rect& r, point about, tilt by, float away);
    // The same for all that `draw` draws. It is drawn anew each time, so that nothing has to be kept.
    void turned(point about, tilt by, float away, const std::function<void()>& draw);

    // Between the two only what lies in the area shows. in_sight() is that area at the place where things are drawn now, so that a
    // long list can leave out the rest.
    void cut(const rect& area);
    void uncut();
    rect in_sight() const;
    rect on_panel(const rect& r) const; // where this is on the panel, without what is cut off
    rect placed(const rect& r) const;   // the same with it

    // What everything after this stands on: one colour, or a picture (ground.h).
    void stand_on(const colour& flat) { m_flat = flat; }
    void stand_on(ID2D1Bitmap1* ground) { m_flat.reset(), m_ground->SetBitmap(ground); }
    void ground(const rect& r, float corner = 0);
    void ground_circle(point middle, float radius);
    // Paints the ground over the content, full at `full` and clear at `clear`: so a list fades at its end. An opacity layer over
    // the whole list looks the same and costs twice the frame on a small graphics chip (FB-Q-02).
    void ground_strip(float left, float right, float full, float clear, float strength);

private:
    float strength_of(const rect& r) const; // how much of it has come, see reached
    // Around the drawing of one piece. False: nothing of it has come.
    class piece {
    public:
        piece(painter& p, const rect& r);
        operator bool() const { return m_strength > 0; }

    private:
        const float m_strength;
        std::optional<moved> m_moved;
    };
    ID2D1SolidColorBrush* ink(const colour& c);
    ID2D1Brush* ground_brush();
    IDWriteTextFormat* sign_format(float size);
    ComPtr<IDWriteTextLayout> layout_of(type t, std::wstring_view s, float w, float h) const;
    void end_in_dots(IDWriteTextFormat* f) const;
    void note_cut(std::wstring_view s, const rect& r); // see look_at()

    ComPtr<ID2D1Factory1> m_factory; // the context's own
    ComPtr<IDWriteFactory3> m_write;
    std::array<ComPtr<IDWriteTextFormat>, static_cast<size_t>(type::count)> m_formats;
    ComPtr<IDWriteTextFormat> m_sign;
    float m_sign_size = 0;
    const wchar_t *m_signs = nullptr, *m_titles = nullptr; // the fonts of icons and of large titles

    ComPtr<ID2D1DeviceContext> m_dc;
    ComPtr<ID2D1SolidColorBrush> m_ink;
    ComPtr<ID2D1BitmapBrush1> m_picture, m_ground;
    std::optional<colour> m_flat; // in the place of m_ground
    std::vector<rect> m_cuts;
    std::optional<arrival> m_edge;
    std::optional<point> m_look_at;
    std::wstring m_cut_text;
    rect m_cut_place{};
    unsigned m_device = 0;
    float m_opacity = 1;
};

} // namespace segno
