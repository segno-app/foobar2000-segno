#include "look/colours.h"

#include <array>
#include <bit>
#include <cmath>

namespace segno {

struct mixer {
    static constexpr colour of(uint32_t rgb) {
        return colour::from_rgb(static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8), static_cast<uint8_t>(rgb));
    }
    static constexpr colour clear(colour c, float a) { return {c.r, c.g, c.b, a}; }
    static constexpr colour mix(colour a, colour b, float t) {
        return {lerp(a.r, b.r, t), lerp(a.g, b.g, t), lerp(a.b, b.b, t), lerp(a.a, b.a, t)};
    }
    static paints mix(const paints& a, const paints& b, float t) {
        using all = std::array<colour, sizeof(paints) / sizeof(colour)>;
        auto x = std::bit_cast<all>(a);
        const auto y = std::bit_cast<all>(b);
        for (size_t i = 0; i < x.size(); ++i) x[i] = mix(x[i], y[i], t);
        return std::bit_cast<paints>(x);
    }
    static COLORREF win32(colour c) {
        auto byte = [](float v) { return static_cast<BYTE>(std::lround(std::clamp(v, 0.f, 1.f) * 255)); };
        return RGB(byte(c.r), byte(c.g), byte(c.b));
    }
    static float brightness(colour c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; }
};

namespace {

constexpr colour white = mixer::of(0xFFFFFF);
constexpr colour quiet_ground = mixer::of(0x090B0D);
constexpr colour quiet_foot = mixer::of(0x08090B);
constexpr float fade_seconds = 0.35f;

constexpr colour clear(colour c, float a) { return mixer::clear(c, a); }

// What both looks take from their ink.
paints inked(colour ink) {
    paints p;
    p.ink = clear(ink, 0.95f);
    p.ink_secondary = clear(ink, 0.62f);
    p.ink_button = clear(ink, 0.82f);
    p.ink_off = clear(ink, 0.28f);
    p.plate = clear(ink, 0.06f);
    p.plate_on = clear(ink, 0.10f);
    p.pane = clear(ink, 0.03f);
    p.bar_line = clear(ink, 0.06f);
    p.grip = clear(ink, 0.25f);
    p.scroll_bar = clear(ink, 0.45f);
    p.cover_tile = clear(ink, 0.07f);
    p.cover_sign = clear(ink, 0.42f);
    p.cover_edge = clear(white, 0.14f);
    return p;
}

bool high_contrast() {
    HIGHCONTRASTW h{.cbSize = sizeof h};
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof h, &h, 0) && (h.dwFlags & HCF_HIGHCONTRASTON);
}

paints desktop_paints() {
    auto of = [](int index) {
        const COLORREF c = GetSysColor(index);
        return colour::from_rgb(GetRValue(c), GetGValue(c), GetBValue(c));
    };
    const colour ground = of(COLOR_WINDOW), ink = of(COLOR_WINDOWTEXT), chosen = of(COLOR_HIGHLIGHT);
    paints p;
    p.ground = p.glow = p.foot = p.pane = p.pane_over = p.bar = p.cover_tile = ground;
    p.ink = p.ink_secondary = p.ink_button = p.bar_line = p.grip = p.scroll_bar = p.cover_sign = p.cover_edge = ink;
    p.ink_off = of(COLOR_GRAYTEXT);
    p.accent = p.accent_text = chosen;
    p.on_accent = of(COLOR_HIGHLIGHTTEXT);
    p.plate = p.plate_on = clear(chosen, 0.35f);
    return p;
}

} // namespace

const album_colours standard_album{mixer::of(0x47949C), mixer::of(0x68BEC7), white, mixer::of(0x3A7B82)};
const now_playing_colours standard_now_playing{mixer::of(0x17383C), white, mixer::of(0x68BEC7)};

paints page_paints(const album_colours& c) {
    if (high_contrast()) return desktop_paints();
    paints p = inked(white);
    p.ground = quiet_ground;
    p.glow = clear(c.backdrop, 0.30f);
    p.foot = p.bar = quiet_foot;
    p.pane_over = mixer::mix(quiet_ground, white, 0.045f);
    p.accent = c.raw;
    p.accent_text = c.text;
    p.on_accent = c.on_accent;
    return p;
}

paints now_playing_paints(const now_playing_colours& c) {
    if (high_contrast()) return desktop_paints();
    paints p = inked(c.ink);
    p.ground = c.ground;
    p.glow = clear(white, 0.10f);
    p.foot = clear(c.ground, 0);
    p.pane_over = p.bar = p.on_accent = c.ground;
    p.accent = p.accent_text = c.accent;
    return p;
}

caption_colours caption_of(const paints& p) {
    return {mixer::win32(p.ground), mixer::win32(p.ink), mixer::brightness(p.ground) < mixer::brightness(p.ink)};
}

void colour_fade::go(const paints& to) {
    if (to == m_to) return;
    m_from = m_now;
    m_to = to;
    m_t = 0;
}

bool colour_fade::step(passed t) {
    if (m_t >= 1) return false;
    m_t = t.at_once ? 1.f : std::min(1.f, m_t + t.seconds / fade_seconds);
    const float eased = m_t < 0.5f ? 4 * m_t * m_t * m_t : 1 - std::pow(2 - 2 * m_t, 3.f) / 2;
    m_now = m_t < 1 ? mixer::mix(m_from, m_to, eased) : m_to;
    return m_t < 1;
}

} // namespace segno
