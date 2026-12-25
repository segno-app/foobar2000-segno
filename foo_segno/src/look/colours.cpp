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
    static constexpr colour over(colour ground, colour ink) { return mix(ground, {ink.r, ink.g, ink.b, 1}, ink.a); }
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
constexpr colour black = mixer::of(0x000000);
constexpr colour quiet_ground = mixer::of(0x090B0D);
constexpr colour quiet_foot = mixer::of(0x08090B);
constexpr float fade_seconds = 0.35f;

constexpr colour clear(colour c, float a) { return mixer::clear(c, a); }

// What both looks take from their ink.
paints inked(colour ink) {
    paints p;
    p.ink = clear(ink, 0.95f);
    p.ink_secondary = clear(ink, 0.62f);
    p.ink_faint = clear(ink, 0.44f);
    p.ink_button = clear(ink, 0.82f);
    p.ink_sign = p.chosen = p.ink;
    p.ink_quiet = clear(ink, 0.48f);
    p.ink_off = clear(ink, 0.28f);
    p.plate = p.row = clear(ink, 0.06f);
    p.plate_on = clear(ink, 0.10f);
    p.row_on = clear(ink, 0.09f);
    p.track = p.volume_rest = clear(ink, 0.22f);
    p.star = clear(ink, 0.38f);
    p.strip_track = clear(ink, 0.16f);
    p.dj_sign = clear(ink, 0.75f);
    p.pane = clear(ink, 0.03f);
    p.pane_over = clear(ink, 0.06f);
    p.bar_line = clear(ink, 0.06f);
    p.grip = clear(ink, 0.25f);
    p.scroll_bar = clear(ink, 0.45f);
    p.cover_tile = clear(ink, 0.07f);
    p.cover_sign = clear(ink, 0.42f);
    p.cover_edge = clear(white, 0.14f);
    p.mark = clear(black, 0.78f);
    p.mark_ink = clear(white, 0.94f);
    p.mark_track = clear(white, 0.20f);
    p.play = clear(black, 0.58f);
    p.play_pointed = clear(black, 0.72f);
    p.play_track = clear(white, 0.30f);
    p.play_row = clear(black, 0.45f);
    p.over = mixer::of(0x26292C);
    p.over_edge = clear(ink, 0.12f);
    p.behind = clear(black, 0.45f);
    p.field = mixer::of(0x15181B);
    p.field_here = mixer::of(0x0D0F11);
    p.field_edge = clear(white, 0.08f);
    p.field_line = clear(white, 0.50f);
    p.fault = mixer::of(0xFF99A4);
    return p;
}

paints desktop_paints() {
    auto of = [](int index) {
        const COLORREF c = GetSysColor(index);
        return colour::from_rgb(GetRValue(c), GetGValue(c), GetBValue(c));
    };
    const colour ground = of(COLOR_WINDOW), ink = of(COLOR_WINDOWTEXT), chosen = of(COLOR_HIGHLIGHT);
    paints p;
    p.ground = p.glow = p.foot = p.bar = p.cover_tile = ground;
    p.ink_sign = p.chosen = ink;
    p.over = p.device = ground;
    p.over_edge = p.device_edge = ink;
    p.behind = clear(ground, 0.5f);
    p.mark = p.play = p.play_pointed = p.play_row = p.field = p.field_here = ground;
    p.ink = p.ink_secondary = p.ink_faint = p.ink_button = p.ink_quiet = p.bar_line = p.grip = p.scroll_bar = p.cover_sign = p.cover_edge = ink;
    p.star = p.dj_sign = p.mark_ink = p.field_edge = p.field_line = p.fault = ink;
    p.ink_off = p.track = p.strip_track = p.volume_rest = p.mark_track = p.play_track = p.wave_top = p.wave_foot = of(COLOR_GRAYTEXT);
    p.accent = p.accent_text = p.round = p.volume = chosen;
    p.on_accent = p.on_round = of(COLOR_HIGHLIGHTTEXT);
    p.plate = p.plate_on = p.row = p.row_on = clear(chosen, 0.35f);
    p.on_accent_line = clear(ground, 0.4f);
    return p;
}

} // namespace

const album_colours standard_album{mixer::of(0x47949C), mixer::of(0x68BEC7), white, mixer::of(0x3A7B82)};
const now_playing_colours standard_now_playing{
    colour::exactly({0.086f, 0.09f, 0.102f}), colour::exactly({0.95f, 0.95f, 0.96f}), colour::exactly({0.62f, 0.76f, 1})};

album_colours colours_of(const accent& a) { return {mixer::of(a.raw), mixer::of(a.text), mixer::of(a.on_accent), mixer::of(a.backdrop)}; }

bool high_contrast() {
    HIGHCONTRASTW h{.cbSize = sizeof h};
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof h, &h, 0) && (h.dwFlags & HCF_HIGHCONTRASTON);
}

paints page_paints(const album_colours& c) {
    if (high_contrast()) return desktop_paints();
    paints p = inked(white);
    p.ground = quiet_ground;
    p.on_accent_line = clear(quiet_ground, 0.4f);
    p.glow = clear(c.backdrop, 0.30f);
    p.foot = p.bar = quiet_foot;
    p.accent = p.round = p.volume = c.raw;
    p.accent_text = c.text;
    p.device = clear(c.raw, 0.14f);
    p.device_edge = clear(c.raw, 0.28f);
    p.on_accent = p.on_round = c.on_accent;
    p.wave_top = clear(c.text, 0.48f);
    p.wave_foot = clear(c.backdrop, 0.12f);
    return p;
}

paints now_playing_paints(const now_playing_colours& c) {
    if (high_contrast()) return desktop_paints();
    paints p = inked(c.ink);
    p.ink = c.ink;
    p.ink_secondary = p.ink_faint = p.ink_quiet = p.star = clear(c.ink, 0.75f);
    p.ink_button = p.ink_sign = p.dj_sign = p.volume = clear(c.ink, 0.9f);
    p.plate = clear(c.ink, 0.12f);
    p.row = p.row_on = p.plate_on = clear(c.ink, 0.1f);
    p.track = p.strip_track = clear(c.ink, 0.24f);
    p.volume_rest = clear(c.ink, 0.25f);
    p.cover_tile = clear(c.ink, 0.09f);
    p.cover_sign = clear(c.ink, 0.35f);
    p.ground = p.bar = p.on_round = p.on_accent = c.ground; // flat: no light and no foot
    p.on_accent_line = clear(c.ground, 0.4f);
    p.shade = clear(black, 0.42f);
    p.accent = p.accent_text = p.chosen = c.accent;
    p.round = c.ink;
    p.over = mixer::mix(c.ground, white, mixer::brightness(c.ground) < mixer::brightness(c.ink) ? 0.1f : 0.5f); // always lighter than the ground
    p.field = p.field_here = c.ground; // in a dialog, which is lighter or darker
    p.field_edge = clear(c.ink, 0.12f);
    p.field_line = clear(c.ink, 0.5f);
    p.fault = c.ink;
    p.device = clear(c.accent, 0.14f);
    p.device_edge = clear(c.accent, 0.28f);
    return p;
}

caption_colours caption_of(const paints& p) {
    return {mixer::win32(p.ground), mixer::win32(p.ink), mixer::brightness(p.ground) < mixer::brightness(p.ink)};
}

COLORREF line_of(const paints& p) { return mixer::win32(mixer::over(p.over, p.over_edge)); }

field_colours field_of(const paints& p) {
    const auto on = [](colour ground, colour ink) { return mixer::win32(mixer::over(ground, ink)); };
    return {mixer::win32(p.field), mixer::win32(p.field_here), on(p.field_here, p.ink), on(p.field_here, p.ink_faint)};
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
