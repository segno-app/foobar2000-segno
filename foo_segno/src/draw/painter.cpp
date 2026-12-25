#include "draw/painter.h"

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
    const wchar_t* const titles = pick(L"Segoe UI Variable Display", L"Segoe UI");
    m_signs = pick(L"Segoe Fluent Icons", L"Segoe MDL2 Assets");

    ComPtr<IDWriteInlineObject> dots;
    auto make = [&](type t, const wchar_t* family, float size, DWRITE_FONT_WEIGHT weight) {
        auto& f = m_formats[static_cast<size_t>(t)];
        m_write->CreateTextFormat(family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"", &f);
        f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER};
        m_write->CreateEllipsisTrimmingSign(f.Get(), dots.ReleaseAndGetAddressOf());
        f->SetTrimming(&trimming, dots.Get());
    };
    make(type::body, words, 14, DWRITE_FONT_WEIGHT_NORMAL);
    make(type::strong, words, 14, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    make(type::queue_title, titles, 20, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    make(type::page_title, titles, 28, DWRITE_FONT_WEIGHT_SEMI_BOLD);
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

ID2D1SolidColorBrush* painter::ink(const colour& c) {
    m_ink->SetColor(c.d2d(m_opacity));
    return m_ink.Get();
}

void painter::box(const rect& r, float corner, const colour& c) {
    if (corner > 0) m_dc->FillRoundedRectangle({r, corner, corner}, ink(c));
    else m_dc->FillRectangle(r, ink(c));
}

void painter::edge(const rect& r, float corner, float thick, const colour& c) {
    const float in = std::max(0.f, corner - thick / 2);
    m_dc->DrawRoundedRectangle({grown(r, -thick / 2), in, in}, ink(c), thick);
}

void painter::text(type t, std::wstring_view s, const rect& r, const colour& c, bool centred) {
    auto* const f = m_formats[static_cast<size_t>(t)].Get();
    f->SetTextAlignment(centred ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING);
    m_dc->DrawText(s.data(), static_cast<UINT32>(s.size()), f, r, ink(c), D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

float painter::text_width(type t, std::wstring_view s) const {
    ComPtr<IDWriteTextLayout> layout;
    DWRITE_TEXT_METRICS m{};
    auto* const f = m_formats[static_cast<size_t>(t)].Get();
    constexpr float room = 10000; // more than any window has
    if (SUCCEEDED(m_write->CreateTextLayout(s.data(), static_cast<UINT32>(s.size()), f, room, room, &layout))) layout->GetMetrics(&m);
    return m.widthIncludingTrailingWhitespace;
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
    m_dc->DrawText(&sign, 1, sign_format(size), {middle.x - size, middle.y - size, middle.x + size, middle.y + size}, ink(c));
}

void painter::picture(ID2D1Bitmap1* bits, const rect& r, float corner) {
    const float k = width(r) / bits->GetSize().width;
    m_picture->SetBitmap(bits);
    // Cubic only where the picture shrinks a lot: there plain sampling skips pixels and shimmers.
    m_picture->SetInterpolationMode1(
        width(r) * scale() < 0.6f * bits->GetPixelSize().width ? D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC : D2D1_INTERPOLATION_MODE_LINEAR);
    m_picture->SetTransform(D2D1::Matrix3x2F::Scale(k, k) * D2D1::Matrix3x2F::Translation(r.left, r.top));
    m_picture->SetOpacity(m_opacity);
    m_dc->FillRoundedRectangle({r, corner, corner}, m_picture.Get());
}

void painter::stand_on(ID2D1Bitmap1* ground) { m_ground->SetBitmap(ground); }

void painter::ground(const rect& r) { m_dc->FillRectangle(r, m_ground.Get()); }

void painter::ground_circle(point middle, float radius) { m_dc->FillEllipse({middle, radius, radius}, m_ground.Get()); }

void painter::ground_strip(float left, float right, float full, float clear, float strength) {
    const D2D1_GRADIENT_STOP stops[] = {{0, {0, 0, 0, strength}}, {1, {}}}; // only the opacity counts
    ComPtr<ID2D1GradientStopCollection> collection;
    ComPtr<ID2D1LinearGradientBrush> mask;
    ComPtr<ID2D1RectangleGeometry> where;
    m_factory->CreateRectangleGeometry({left, std::min(full, clear), right, std::max(full, clear)}, &where);
    m_dc->CreateGradientStopCollection(stops, 2, &collection);
    m_dc->CreateLinearGradientBrush({{0, full}, {0, clear}}, collection.Get(), &mask);
    m_dc->FillGeometry(where.Get(), m_ground.Get(), mask.Get());
}

} // namespace segno
