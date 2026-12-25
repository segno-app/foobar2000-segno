#include "draw/ground.h"

#include "look/measures.h"

#include <cmath>
#include <initializer_list>
#include <random>
#include <vector>

namespace segno {
namespace {

// More than eight bits for each colour: the steps of eight are what shows as bands in a large dark light.
constexpr D2D1_PIXEL_FORMAT fine{DXGI_FORMAT_R16G16B16A16_FLOAT, D2D1_ALPHA_MODE_PREMULTIPLIED};
constexpr UINT noise_side = 128;

ComPtr<ID2D1GradientStopCollection> stops(ID2D1DeviceContext* dc, const D2D1_GRADIENT_STOP& a, const D2D1_GRADIENT_STOP& b) {
    const D2D1_GRADIENT_STOP both[] = {a, b};
    ComPtr<ID2D1GradientStopCollection1> s;
    dc->CreateGradientStopCollection(both, 2, D2D1_COLOR_SPACE_SRGB, D2D1_COLOR_SPACE_SRGB, D2D1_BUFFER_PRECISION_16BPC_FLOAT,
        D2D1_EXTEND_MODE_CLAMP, D2D1_COLOR_INTERPOLATION_MODE_STRAIGHT, &s);
    return s;
}

} // namespace

// Noise of half a step to both sides, so that the step to eight bits falls at random and no edge of a band is left.
void ground::make_noise(ID2D1DeviceContext* dc) {
    std::minstd_rand random;
    std::uniform_real_distribution<float> step(-0.5f / 255, 0.5f / 255);
    std::vector<float> pixels(size_t{4} * noise_side * noise_side);
    for (size_t i = 0; i < pixels.size(); i += 4) pixels[i] = pixels[i + 1] = pixels[i + 2] = step(random);
    dc->CreateBitmap({noise_side, noise_side}, pixels.data(), noise_side * 4 * sizeof(float),
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE, {DXGI_FORMAT_R32G32B32A32_FLOAT, D2D1_ALPHA_MODE_PREMULTIPLIED}), &m_noise);
}

light_place page_light(float w, float h) {
    using namespace measure;
    return {{w * glow_x, h * glow_y}, {w * glow_wide, h * glow_high}};
}

void ground::lay(painter& p, const paints& c, float w, float h, const light_place& light) {
    auto* const dc = p.dc();
    const float dpi = 96 * p.scale();
    const D2D1_SIZE_U pixels{static_cast<UINT>(std::ceil(w * p.scale())), static_cast<UINT>(std::ceil(h * p.scale()))};
    const bool same_device = m_device == p.device() && m_picture;
    const bool same_size = same_device && m_picture->GetPixelSize().width == pixels.width && m_picture->GetPixelSize().height == pixels.height;
    if (!same_device) make_noise(dc);
    if (!same_size) dc->CreateBitmap(pixels, nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, fine, dpi, dpi), m_picture.ReleaseAndGetAddressOf());
    if (!m_picture) return;
    if (!same_size || c.ground != m_ground || c.glow != m_glow || c.foot != m_foot || c.shade != m_shade || light != m_light) {
        m_ground = c.ground;
        m_glow = c.glow;
        m_foot = c.foot;
        m_shade = c.shade;
        m_light = light;
        m_device = p.device();
        ComPtr<ID2D1Image> target;
        dc->GetTarget(&target);
        dc->SetTarget(m_picture.Get());
        paint(dc, w, h);
        dc->SetTarget(target.Get());
    }
    p.stand_on(m_picture.Get());
}

// A blurred box. It is part of the picture, so it costs nothing while the cover stands still.
void ground::paint_shadow(ID2D1DeviceContext* dc) const {
    ComPtr<ID2D1CommandList> shape;
    ComPtr<ID2D1Effect> blur;
    ComPtr<ID2D1Image> target;
    ComPtr<ID2D1SolidColorBrush> shade;
    dc->GetTarget(&target);
    dc->CreateCommandList(&shape);
    dc->CreateSolidColorBrush(m_shade.d2d(), &shade);
    dc->SetTarget(shape.Get());
    dc->FillRectangle(m_light.shaded, shade.Get());
    shape->Close();
    dc->SetTarget(target.Get());
    if (FAILED(dc->CreateEffect(CLSID_D2D1GaussianBlur, &blur))) return;
    blur->SetInput(0, shape.Get());
    blur->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, measure::shadow_soft * width(m_light.shaded));
    dc->DrawImage(blur.Get(), point{0, measure::shadow_down * width(m_light.shaded)});
}

void ground::paint(ID2D1DeviceContext* dc, float w, float h) const {
    using namespace measure;
    const rect all{0, 0, w, h};
    ComPtr<ID2D1SolidColorBrush> plain;
    // On a whole step of eight bits, so that the noise changes it only where the shadow or the light does.
    auto flat = m_ground.d2d();
    for (float* const part : {&flat.r, &flat.g, &flat.b}) *part = std::round(*part * 255) / 255;
    dc->CreateSolidColorBrush(flat, &plain);
    dc->FillRectangle(all, plain.Get());
    if (width(m_light.shaded) > 0) paint_shadow(dc);
    if (m_light.reach.width <= 0) {
        const float side = width(m_light.shaded), down = shadow_down * side; // Windows ends the blur at three deviations
        const rect shadow = grown(m_light.shaded, 3 * shadow_soft * side);
        return paint_noise(dc, {shadow.left, shadow.top + down, shadow.right, shadow.bottom + down});
    }

    ComPtr<ID2D1RadialGradientBrush> light;
    dc->CreateRadialGradientBrush({m_light.middle, {}, m_light.reach.width, m_light.reach.height},
        stops(dc, {0, m_glow.d2d()}, {1, m_glow.d2d(0)}).Get(), &light);
    dc->FillRectangle(all, light.Get());

    // Flat at the foot, where the player bar is, and at the top, where the window's caption goes on in the same colour.
    ComPtr<ID2D1LinearGradientBrush> foot, top;
    dc->CreateLinearGradientBrush({{0, h - player}, {0, h - ground_foot}}, stops(dc, {0, m_foot.d2d()}, {1, m_foot.d2d(0)}).Get(), &foot);
    if (m_light.foot) dc->FillRectangle(all, foot.Get());
    dc->CreateLinearGradientBrush({{0, 0}, {0, ground_top}}, stops(dc, {0, m_ground.d2d()}, {1, m_ground.d2d(0)}).Get(), &top);
    dc->FillRectangle(all, top.Get());
    paint_noise(dc, all);
}

void ground::paint_noise(ID2D1DeviceContext* dc, const rect& where) const {
    ComPtr<ID2D1BitmapBrush1> noise;
    dc->CreateBitmapBrush(m_noise.Get(), D2D1::BitmapBrushProperties1(D2D1_EXTEND_MODE_WRAP, D2D1_EXTEND_MODE_WRAP), &noise);
    dc->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_ADD);
    dc->FillRectangle(where, noise.Get());
    dc->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
}

} // namespace segno
