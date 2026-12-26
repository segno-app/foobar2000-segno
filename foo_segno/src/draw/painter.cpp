#include "draw/painter.h"

#include "draw/spring.h"
#include "look/measures.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace segno {

painter::painter() {
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory3), reinterpret_cast<IUnknown**>(m_write.GetAddressOf()));
    ComPtr<IDWriteFontCollection> fonts;
    m_write->GetSystemFontCollection(&fonts);
    // Windows 10 lacks the first of each pair.
    auto pick = [&](const wchar_t* first, const wchar_t* second) {
        UINT32 index = 0;
        BOOL there = FALSE;
        if (fonts) fonts->FindFamilyName(first, &index, &there);
        return there ? first : second;
    };
    const wchar_t* const words = pick(L"Segoe UI Variable Text", L"Segoe UI");
    const wchar_t* const fine = pick(L"Segoe UI Variable Small", L"Segoe UI");
    const wchar_t* const titles = m_titles = pick(L"Segoe UI Variable Display", L"Segoe UI");
    m_signs = pick(L"Segoe Fluent Icons", L"Segoe MDL2 Assets");

    auto make = [&](type t, const wchar_t* family, float size, DWRITE_FONT_WEIGHT weight) {
        auto& f = m_formats[static_cast<size_t>(t)];
        m_write->CreateTextFormat(family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"", &f);
        f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        end_in_dots(f.Get());
    };
    make(type::mark, fine, 10, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    make(type::mark_large, fine, 12, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    make(type::minor, words, 12, DWRITE_FONT_WEIGHT_NORMAL);
    make(type::facts, words, 13, DWRITE_FONT_WEIGHT_NORMAL);
    make(type::body, words, 14, DWRITE_FONT_WEIGHT_NORMAL);
    make(type::strong, words, 14, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    make(type::row, words, 15, DWRITE_FONT_WEIGHT_NORMAL);
    make(type::row_strong, words, 15, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    make(type::shelf_title, titles, 16, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    make(type::title, titles, 20, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    make(type::heading, titles, 22, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    make(type::welcome, titles, 32, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    make(type::album_title, titles, 40, DWRITE_FONT_WEIGHT_SEMI_BOLD);
}

void painter::end_in_dots(IDWriteTextFormat* f) const {
    const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER};
    ComPtr<IDWriteInlineObject> dots;
    m_write->CreateEllipsisTrimmingSign(f, &dots);
    f->SetTrimming(&trimming, dots.Get());
}

void painter::use(ID2D1DeviceContext* dc) {
    if (dc == m_dc.Get()) return;
    m_ink.Reset();
    m_picture.Reset();
    m_ground.Reset();
    m_factory.Reset();
    m_dc = dc;
    ++m_device;
    if (!dc) return;
    ComPtr<ID2D1Factory> factory;
    dc->GetFactory(&factory);
    factory.As(&m_factory);
    dc->CreateSolidColorBrush(colour().d2d(), &m_ink);
    dc->CreateBitmapBrush(nullptr, D2D1::BitmapBrushProperties1(), &m_picture);
    dc->CreateBitmapBrush(nullptr, D2D1::BitmapBrushProperties1(), &m_ground);
    dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); // ClearType's colours show on a coloured ground
}

float painter::scale() const {
    float x = 96, y = 96;
    if (m_dc) m_dc->GetDpi(&x, &y);
    return y / 96;
}

painter::moved::moved(painter& p, float opacity, float dx, float dy) : m_p(p), m_opacity(p.m_opacity) {
    p.m_opacity *= opacity;
    p.m_dc->GetTransform(&m_place);
    p.m_dc->SetTransform(D2D1::Matrix3x2F::Translation(dx, dy) * *D2D1::Matrix3x2F::ReinterpretBaseType(&m_place));
}
painter::moved::~moved() {
    m_p.m_opacity = m_opacity;
    m_p.m_dc->SetTransform(m_place);
}

painter::afresh::afresh(painter& p)
    : m_p(p), m_opacity(std::exchange(p.m_opacity, 1.f)), m_cuts(std::exchange(p.m_cuts, {})), m_edge(std::exchange(p.m_edge, {})), m_look_at(std::exchange(p.m_look_at, {})) {
    p.m_dc->GetTransform(&m_place);
    p.m_dc->SetTransform(D2D1::Matrix3x2F::Identity());
}
painter::afresh::~afresh() {
    m_p.m_opacity = m_opacity;
    m_p.m_cuts = std::move(m_cuts);
    m_p.m_edge = m_edge;
    m_p.m_look_at = m_look_at;
    m_p.m_dc->SetTransform(m_place);
}

painter::within_circle::within_circle(painter& p, point middle, float radius) : m_p(p) {
    ComPtr<ID2D1EllipseGeometry> shape;
    p.m_factory->CreateEllipseGeometry({middle, radius, radius}, &shape);
    p.m_dc->PushLayer(D2D1::LayerParameters1(D2D1::InfiniteRect(), shape.Get()), nullptr);
}
painter::within_circle::~within_circle() { m_p.m_dc->PopLayer(); }

static rect around(point m, float reach) { return {m.x - reach, m.y - reach, m.x + reach, m.y + reach}; }

float painter::strength_of(const rect& r) const {
    if (!m_edge) return 1;
    if (m_edge->radius <= 0) return 0;
    const D2D1_SIZE_F size = m_dc->GetSize();
    rect there = on_panel(r);
    there.left = std::clamp(there.left, 0.f, size.width);
    there.right = std::clamp(there.right, 0.f, size.width);
    there.top = std::clamp(there.top, 0.f, size.height);
    there.bottom = std::clamp(there.bottom, 0.f, size.height);
    const point& m = m_edge->middle;
    const float corner = std::hypot(std::max(std::abs(there.left - m.x), std::abs(there.right - m.x)), std::max(std::abs(there.top - m.y), std::abs(there.bottom - m.y)));
    return std::clamp((m_edge->radius - corner * (1 - measure::page_edge)) / (m_edge->all * measure::page_edge), 0.f, 1.f);
}

painter::piece::piece(painter& p, const rect& r) : m_strength(p.strength_of(r)) {
    if (m_strength <= 0 || m_strength >= 1) return;
    const point from = p.m_edge->middle, m = centre(p.placed(r));
    const float nearer = measure::page_piece * (1 - m_strength) / std::max(1.f, std::hypot(m.x - from.x, m.y - from.y));
    m_moved.emplace(p, m_strength, (from.x - m.x) * nearer, (from.y - m.y) * nearer);
}

ID2D1SolidColorBrush* painter::ink(const colour& c) {
    m_ink->SetColor(c.d2d(m_opacity));
    return m_ink.Get();
}

void painter::box(const rect& r, float corner, const colour& c) {
    const piece one(*this, r);
    if (!one) return;
    if (corner > 0) m_dc->FillRoundedRectangle({r, corner, corner}, ink(c));
    else m_dc->FillRectangle(r, ink(c));
}

void painter::edge(const rect& r, float corner, float thick, const colour& c) {
    const piece one(*this, r);
    if (!one) return;
    const float in = std::max(0.f, corner - thick / 2);
    m_dc->DrawRoundedRectangle({grown(r, -thick / 2), in, in}, ink(c), thick);
}

void painter::ring(point middle, float radius, float thick, float part, const colour& c, float from) {
    if (part <= 0) return;
    const piece one(*this, around(middle, radius));
    if (!one) return;
    if (part >= 1) return m_dc->DrawEllipse({middle, radius, radius}, ink(c), thick);
    ComPtr<ID2D1PathGeometry> path;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(m_factory->CreatePathGeometry(&path)) || FAILED(path->Open(&sink))) return;
    const auto on_circle = [&](float turn) {
        const float angle = turn * 2 * std::numbers::pi_v<float>;
        return point{middle.x + radius * std::sin(angle), middle.y - radius * std::cos(angle)};
    };
    sink->BeginFigure(on_circle(from), D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddArc({on_circle(from + part), {radius, radius}, 0,
        D2D1_SWEEP_DIRECTION_CLOCKWISE, part > 0.5f ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL});
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();
    m_dc->DrawGeometry(path.Get(), ink(c), thick);
}

void painter::shadow(const rect& r, float corner, float down, float soft, const colour& c, float top_inset) {
    const piece one(*this, r);
    if (!one) return;
    ComPtr<ID2D1CommandList> shape;
    ComPtr<ID2D1Effect> blur;
    ComPtr<ID2D1Image> target;
    D2D1_MATRIX_3X2_F place{};
    if (FAILED(m_dc->CreateEffect(CLSID_D2D1GaussianBlur, &blur)) || FAILED(m_dc->CreateCommandList(&shape))) return;
    m_dc->GetTarget(&target);
    m_dc->GetTransform(&place);
    m_dc->SetTarget(shape.Get());
    m_dc->SetTransform(D2D1::Matrix3x2F::Identity());
    const rect box{r.left, std::min(r.top + top_inset, r.bottom), r.right, r.bottom};
    m_dc->FillRoundedRectangle({box, corner, corner}, ink(c));
    shape->Close();
    m_dc->SetTarget(target.Get());
    m_dc->SetTransform(place);
    blur->SetInput(0, shape.Get());
    blur->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, soft / 2);
    m_dc->DrawImage(blur.Get(), point{0, down});
}

void painter::sign(std::span<const point> curve, point to, float thick, const colour& c) {
    const piece one(*this, around(to, 0));
    if (!one) return;
    ComPtr<ID2D1PathGeometry> path;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(m_factory->CreatePathGeometry(&path)) || FAILED(path->Open(&sink))) return;
    const auto there = [&](size_t i) { return point{curve[i].x + to.x, curve[i].y + to.y}; };
    sink->BeginFigure(there(0), thick > 0 ? D2D1_FIGURE_BEGIN_HOLLOW : D2D1_FIGURE_BEGIN_FILLED);
    for (size_t i = 1; i + 2 < curve.size(); i += 3) sink->AddBezier({there(i), there(i + 1), there(i + 2)});
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();
    if (thick > 0) m_dc->DrawGeometry(path.Get(), ink(c), thick);
    else m_dc->FillGeometry(path.Get(), ink(c));
}

void painter::disc(point middle, float radius, const colour& c) {
    if (const piece one(*this, around(middle, radius)); one) m_dc->FillEllipse({middle, radius, radius}, ink(c));
}

void painter::boxes(std::span<const rect> all, float corner, const colour& top, const colour& foot) {
    if (all.empty()) return;
    const auto stops = std::to_array<D2D1_GRADIENT_STOP>({{0, top.d2d(m_opacity)}, {1, foot.d2d(m_opacity)}});
    float from = never, to = -never;
    for (const rect& r : all) from = std::min(from, r.top), to = std::max(to, r.bottom);
    ComPtr<ID2D1GradientStopCollection> collection;
    ComPtr<ID2D1LinearGradientBrush> brush;
    m_dc->CreateGradientStopCollection(stops.data(), 2, &collection);
    if (FAILED(m_dc->CreateLinearGradientBrush({{0, from}, {0, to}}, collection.Get(), &brush))) return;
    for (const rect& r : all)
        if (strength_of(r) == 1) m_dc->FillRoundedRectangle({r, corner, corner}, brush.Get());
}

static float spacing_of(type t) { return t == type::album_title ? -0.3f : 0.f; }

void painter::note_cut(std::wstring_view s, const rect& r) {
    m_cut_text = s;
    m_cut_place = on_panel(r);
}

void painter::text(type t, std::wstring_view s, const rect& r, const colour& c, side at) {
    if (m_look_at && inside(on_panel(r), *m_look_at) && text_width(t, s) > width(r) + 0.5f) note_cut(s, r);
    rect letters = r; // a short line comes before its place is reached whole
    if (strength_of(r) < 1 && m_edge->radius > 0) {
        const float wide = std::min(width(r), text_width(t, s)), free = width(r) - wide;
        letters.left += at == side::left ? 0 : at == side::right ? free : free / 2;
        letters.right = letters.left + wide;
    }
    const piece one(*this, letters);
    if (!one) return;
    auto* const f = m_formats[static_cast<size_t>(t)].Get();
    if (spacing_of(t) != 0) { // only the largest titles, which stand at the left
        if (const auto l = layout_of(t, s, width(r), height(r))) m_dc->DrawTextLayout({r.left, r.top}, l.Get(), ink(c), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        return;
    }
    f->SetTextAlignment(at == side::left ? DWRITE_TEXT_ALIGNMENT_LEADING : at == side::right ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_CENTER);
    m_dc->DrawText(s.data(), static_cast<UINT32>(s.size()), f, r, ink(c), D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

float painter::text_width(type t, std::wstring_view s) const {
    DWRITE_TEXT_METRICS m{};
    constexpr float room = 10000; // more than any window has
    if (const auto l = layout_of(t, s, room, room)) l->GetMetrics(&m);
    return m.widthIncludingTrailingWhitespace;
}

std::vector<std::wstring> painter::lines(type t, std::wstring_view s, float w) const {
    std::vector<std::wstring> all;
    const auto l = s.empty() ? nullptr : layout_of(t, s, w, 0);
    if (!l) return all;
    l->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
    UINT32 count = 0;
    l->GetLineMetrics(nullptr, 0, &count);
    std::vector<DWRITE_LINE_METRICS> found(count);
    if (FAILED(l->GetLineMetrics(found.data(), count, &count))) return all;
    size_t from = 0;
    for (const auto& one : found) all.emplace_back(s.substr(from, one.length - one.trailingWhitespaceLength)), from += one.length;
    return all;
}

ComPtr<IDWriteTextLayout> painter::title(std::wstring_view s, float size, float w, float line, int lines) const {
    ComPtr<IDWriteTextFormat> f;
    m_write->CreateTextFormat(m_titles, nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"", &f);
    f->SetWordWrapping(lines > 1 ? DWRITE_WORD_WRAPPING_EMERGENCY_BREAK : DWRITE_WORD_WRAPPING_NO_WRAP); // a word that is too long for a line goes on in the next
    f->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, line, line * 0.81f); // the same whatever font has the letters
    end_in_dots(f.Get());
    ComPtr<IDWriteTextLayout> layout;
    ComPtr<IDWriteTextLayout1> spaced;
    const auto count = static_cast<UINT32>(s.size());
    m_write->CreateTextLayout(s.data(), count, f.Get(), w, line * static_cast<float>(lines) + 0.5f, &layout);
    if (layout && SUCCEEDED(layout.As(&spaced))) spaced->SetCharacterSpacing(0, -0.02f * size, 0, {0, count}); // large letters stand a little closer
    return layout;
}

void painter::text(IDWriteTextLayout* made, std::wstring_view s, const rect& r, const colour& c) {
    if (!made) return;
    if (m_look_at && inside(on_panel(r), *m_look_at)) {
        UINT32 count = 0;
        made->GetLineMetrics(nullptr, 0, &count);
        std::vector<DWRITE_LINE_METRICS> found(count);
        if (SUCCEEDED(made->GetLineMetrics(found.data(), count, &count)) && std::ranges::any_of(found, [](const DWRITE_LINE_METRICS& l) { return l.isTrimmed; })) note_cut(s, r);
    }
    DWRITE_TEXT_METRICS words{};
    made->GetMetrics(&words);
    const piece one(*this, {r.left, r.top, r.left + words.width, r.bottom});
    if (!one) return;
    m_dc->DrawTextLayout({r.left, r.top}, made, ink(c));
}

ComPtr<IDWriteTextLayout> painter::layout_of(type t, std::wstring_view s, float w, float h) const {
    ComPtr<IDWriteTextLayout> layout;
    ComPtr<IDWriteTextLayout1> spaced;
    m_write->CreateTextLayout(s.data(), static_cast<UINT32>(s.size()), m_formats[static_cast<size_t>(t)].Get(), w, h, &layout);
    if (layout && spacing_of(t) != 0 && SUCCEEDED(layout.As(&spaced))) spaced->SetCharacterSpacing(0, spacing_of(t), 0, {0, static_cast<UINT32>(s.size())});
    return layout;
}

IDWriteTextFormat* painter::sign_format(float size) {
    if (size != m_sign_size) {
        m_write->CreateTextFormat(m_signs, nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            size, L"", m_sign.ReleaseAndGetAddressOf());
        m_sign->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_sign->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        m_sign->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        m_sign_size = size;
    }
    return m_sign.Get();
}

void painter::icon(wchar_t sign, point middle, float size, const colour& c) {
    const piece one(*this, around(middle, size / 2));
    if (!one) return;
    m_dc->DrawText(&sign, 1, sign_format(size), {middle.x - size, middle.y - size, middle.x + size, middle.y + size}, ink(c));
}

void painter::picture(ID2D1Bitmap1* bits, const rect& r, float corner, std::optional<rect> part_of) {
    const piece one(*this, part_of.value_or(r));
    if (!one) return;
    const float k = width(r) / bits->GetSize().width;
    m_picture->SetBitmap(bits);
    // Cubic only where the picture shrinks a lot: there plain sampling skips pixels and shimmers.
    m_picture->SetInterpolationMode1(
        width(r) * scale() < 0.6f * bits->GetPixelSize().width ? D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC : D2D1_INTERPOLATION_MODE_LINEAR);
    m_picture->SetTransform(D2D1::Matrix3x2F::Scale(k, k) * D2D1::Matrix3x2F::Translation(r.left, r.top));
    m_picture->SetOpacity(m_opacity);
    if (part_of) m_dc->PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_ALIASED);
    m_dc->FillRoundedRectangle({part_of.value_or(r), corner, corner}, m_picture.Get());
    if (part_of) m_dc->PopAxisAlignedClip();
}

void painter::picture(const std::vector<uint32_t>& square, const rect& r) {
    const auto side = static_cast<UINT32>(std::lround(std::sqrt(static_cast<double>(square.size()))));
    ComPtr<ID2D1Bitmap1> bits;
    if (SUCCEEDED(m_dc->CreateBitmap({side, side}, square.data(), side * 4,
            D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &bits)))
        picture(bits.Get(), r, 0);
}

void painter::play_sign(point middle, float high, float pause, const colour& c) {
    const piece one(*this, around(middle, high / 2));
    if (!one) return;
    // Each half of the triangle becomes one bar. In parts of the height, without the round line about them.
    constexpr point play[2][4] = {{{0, 0}, {0.5f, 0.25f}, {0.5f, 0.75f}, {0, 1}}, {{0.5f, 0.25f}, {1, 0.5f}, {1, 0.5f}, {0.5f, 0.75f}}};
    constexpr point bars[2][4] = {{{0.04f, 0}, {0.34f, 0}, {0.34f, 1}, {0.04f, 1}}, {{0.66f, 0}, {0.96f, 0}, {0.96f, 1}, {0.66f, 1}}};
    const float line = high * 0.09f, inner = high - line;
    ComPtr<ID2D1PathGeometry> path;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(m_factory->CreatePathGeometry(&path)) || FAILED(path->Open(&sink))) return;
    for (int half = 0; half < 2; ++half) {
        D2D1_POINT_2F to[4];
        for (int i = 0; i < 4; ++i) {
            const point &from = play[half][i], &end = bars[half][i];
            to[i] = {middle.x + (std::lerp(from.x, end.x, pause) - std::lerp(0.4f, 0.5f, pause)) * inner, middle.y + (std::lerp(from.y, end.y, pause) - 0.5f) * inner};
        }
        sink->BeginFigure(to[0], D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLines(to + 1, 3);
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    }
    if (FAILED(sink->Close())) return;
    m_dc->FillGeometry(path.Get(), ink(c));
    ComPtr<ID2D1StrokeStyle> round;
    m_factory->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND), nullptr, 0, &round);
    m_dc->DrawGeometry(path.Get(), ink(c), line, round.Get());
}

static D2D1::Matrix4x4F in_space(point about, tilt by, float away) {
    using space = D2D1::Matrix4x4F;
    return space::Translation(-about.x, -about.y, 0) * space::RotationX(-by.down) * space::RotationY(by.across) * space::PerspectiveProjection(away) * space::Translation(about.x, about.y, 0);
}

void painter::turned(ID2D1Bitmap1* bits, const rect& r, point about, tilt by, float away) {
    const piece one(*this, r);
    if (!one) return;
    const auto seen = in_space(about, by, away);
    m_dc->DrawBitmap(bits, &r, m_opacity, D2D1_INTERPOLATION_MODE_ANISOTROPIC, nullptr, &seen);
}

void painter::turned(point about, tilt by, float away, const std::function<void()>& draw) {
    ComPtr<ID2D1CommandList> flat;
    ComPtr<ID2D1Effect> space;
    ComPtr<ID2D1Image> target;
    D2D1_MATRIX_3X2_F place{};
    if (FAILED(m_dc->CreateEffect(CLSID_D2D13DTransform, &space)) || FAILED(m_dc->CreateCommandList(&flat))) return;
    m_dc->GetTarget(&target);
    m_dc->GetTransform(&place);
    m_dc->SetTarget(flat.Get());
    m_dc->SetTransform(D2D1::Matrix3x2F::Identity());
    draw();
    flat->Close();
    m_dc->SetTarget(target.Get());
    m_dc->SetTransform(place);
    space->SetInput(0, flat.Get());
    space->SetValue(D2D1_3DTRANSFORM_PROP_INTERPOLATION_MODE, D2D1_3DTRANSFORM_INTERPOLATION_MODE_ANISOTROPIC);
    space->SetValue(D2D1_3DTRANSFORM_PROP_BORDER_MODE, D2D1_BORDER_MODE_SOFT);
    space->SetValue(D2D1_3DTRANSFORM_PROP_TRANSFORM_MATRIX, static_cast<const D2D1_MATRIX_4X4_F&>(in_space(about, by, away)));
    m_dc->DrawImage(space.Get());
}

void painter::picture_within(ID2D1Bitmap1* bits, point middle, float radius) {
    m_picture->SetBitmap(bits);
    m_picture->SetInterpolationMode1(D2D1_INTERPOLATION_MODE_LINEAR);
    m_picture->SetTransform(D2D1::Matrix3x2F::Identity());
    m_picture->SetOpacity(m_opacity);
    m_dc->FillEllipse({middle, radius, radius}, m_picture.Get());
}

// The opposite of strength_of(), for places instead of pieces.
void painter::lost_to(const colour& c, point middle, float radius, float all) {
    if (radius <= 0) return;
    const float gone = radius / (1 - measure::page_edge), whole = std::max(0.f, (radius - all * measure::page_edge) / (1 - measure::page_edge));
    const auto ground = c.d2d();
    const D2D1_GRADIENT_STOP stops[] = {{whole / gone, {ground.r, ground.g, ground.b, 0}}, {1, ground}};
    ComPtr<ID2D1GradientStopCollection> collection;
    ComPtr<ID2D1RadialGradientBrush> brush;
    m_dc->CreateGradientStopCollection(stops, 2, &collection);
    if (FAILED(m_dc->CreateRadialGradientBrush({middle, {}, gone, gone}, collection.Get(), &brush))) return;
    m_dc->FillEllipse({middle, radius, radius}, brush.Get());
}

ComPtr<ID2D1Bitmap1> painter::painted(float w, float h, float dpi, const std::function<void()>& draw) {
    ComPtr<ID2D1Bitmap1> made;
    const D2D1_SIZE_U pixels{static_cast<UINT32>(std::ceil(w * dpi / 96)), static_cast<UINT32>(std::ceil(h * dpi / 96))};
    m_dc->CreateBitmap(pixels, nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, {DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED}, dpi, dpi), &made);
    if (!made) return made;
    ComPtr<ID2D1Image> target;
    const afresh whole(*this);
    float dpi_x = 0, dpi_y = 0;
    m_dc->GetDpi(&dpi_x, &dpi_y);
    m_dc->GetTarget(&target);
    m_dc->SetTarget(made.Get());
    m_dc->SetDpi(dpi, dpi);
    m_dc->Clear();
    draw();
    m_dc->SetTarget(target.Get());
    m_dc->SetDpi(dpi_x, dpi_y);
    return made;
}

ComPtr<ID2D1Bitmap1> painter::painted_now(float w, float h, const std::function<void()>& draw) {
    if (!m_dc) return {};
    m_dc->BeginDraw();
    const auto made = painted(w, h, 96 * scale(), draw);
    return SUCCEEDED(m_dc->EndDraw()) ? made : nullptr; // the next frame finds out that the device is gone
}

void painter::give_back_memory() {
    ComPtr<ID2D1Device> device;
    m_dc->GetDevice(&device);
    device->ClearResources();
}

void painter::cut(const rect& area) {
    m_dc->PushAxisAlignedClip(area, D2D1_ANTIALIAS_MODE_ALIASED);
    m_cuts.push_back(on_panel(area));
}

rect painter::placed(const rect& r) const {
    D2D1_MATRIX_3X2_F now;
    m_dc->GetTransform(&now);
    return {r.left + now.dx, r.top + now.dy, r.right + now.dx, r.bottom + now.dy};
}

rect painter::on_panel(const rect& r) const {
    rect there = placed(r);
    if (!m_cuts.empty()) {
        there.top = std::max(there.top, m_cuts.back().top);
        there.bottom = std::min(there.bottom, m_cuts.back().bottom);
    }
    return there;
}

void painter::uncut() {
    m_dc->PopAxisAlignedClip();
    m_cuts.pop_back();
}

rect painter::in_sight() const {
    const D2D1_SIZE_F all = m_dc->GetSize();
    const rect on_panel = m_cuts.empty() ? rect{0, 0, all.width, all.height} : m_cuts.back();
    D2D1_MATRIX_3X2_F now;
    m_dc->GetTransform(&now);
    return {on_panel.left - now.dx, on_panel.top - now.dy, on_panel.right - now.dx, on_panel.bottom - now.dy};
}

// It is as strong as ever while things on it come and go.
ID2D1Brush* painter::ground_brush() {
    if (!m_flat) return m_ground.Get();
    m_ink->SetColor(m_flat->d2d());
    return m_ink.Get();
}

void painter::ground(const rect& r, float corner) {
    if (m_look_at && inside(on_panel(r), *m_look_at)) m_cut_text.clear(); // it is covered
    m_dc->FillRoundedRectangle({r, corner, corner}, ground_brush());
}

void painter::ground_circle(point middle, float radius) { m_dc->FillEllipse({middle, radius, radius}, ground_brush()); }

void painter::ground_strip(float left, float right, float full, float clear, float strength) {
    if (strength_of({left, std::min(full, clear), right, std::max(full, clear)}) < 1) return;
    // Over a picture only the opacity counts.
    const auto from = m_flat.value_or(colour::exactly({})).d2d(strength);
    const D2D1_GRADIENT_STOP stops[] = {{0, from}, {1, {from.r, from.g, from.b, 0}}};
    ComPtr<ID2D1GradientStopCollection> collection;
    ComPtr<ID2D1LinearGradientBrush> mask;
    ComPtr<ID2D1RectangleGeometry> where;
    m_factory->CreateRectangleGeometry({left, std::min(full, clear), right, std::max(full, clear)}, &where);
    m_dc->CreateGradientStopCollection(stops, 2, &collection);
    m_dc->CreateLinearGradientBrush({{0, full}, {0, clear}}, collection.Get(), &mask);
    if (m_flat) m_dc->FillGeometry(where.Get(), mask.Get());
    else m_dc->FillGeometry(where.Get(), m_ground.Get(), mask.Get());
}

} // namespace segno
