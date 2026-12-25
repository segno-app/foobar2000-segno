#include "look/colours.h"

#include "look/cover_colours.h"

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
constexpr cover_palette neutral_dark{mixer::of(0x16171A), mixer::of(0xF2F2F5), mixer::of(0xF2F2F5)}, neutral_light{mixer::of(0xE9EAED), mixer::of(0x17181B), mixer::of(0x17181B)};
constexpr float least_contrast = 4.5f; // of words (WCAG 2, AA)
constexpr float fade_seconds = 0.35f;

constexpr colour clear(colour c, float a) { return mixer::clear(c, a); }

bool is_dark(const cover_palette& c) { return mixer::brightness(c.ground) < mixer::brightness(c.ink); }
float contrast_of(colour a, colour b) { return contrast(a.d2d(), b.d2d()); }

constexpr float row_share = 0.10f, over_row_share = 0.06f; // of the ink in the plate under a row

// The ink for what is second: as faint as it can be read, also on the plate of a row.
colour second_ink(const cover_palette& c, float plate = row_share) {
    const colour row = mixer::mix(c.ground, c.ink, plate);
    int percent = 75;
    while (percent < 100 && contrast_of(mixer::mix(row, c.ink, static_cast<float>(percent) / 100), row) < least_contrast) ++percent;
    return clear(c.ink, static_cast<float>(percent) / 100);
}

// Lighter than the page, as far as the ink can be read on it and on a row there: it is not the cover's colour, so it can give way.
colour over_of(const cover_palette& c) {
    const bool dark = is_dark(c);
    const colour lighter = mixer::mix(c.ground, white, dark ? 0.10f : 0.50f), away = dark ? black : white;
    colour over = lighter;
    for (int percent = 1; percent <= 100 && contrast_of(mixer::mix(over, c.ink, over_row_share), c.ink) < least_contrast; ++percent) over = mixer::mix(lighter, away, static_cast<float>(percent) / 100);
    return over;
}

// The rules that are the same for every page.
paints made_of(const cover_palette& c) {
    const bool dark = is_dark(c);
    const colour ink = c.ink;
    paints p;
    p.ground = p.bar = p.on_accent = p.on_round = c.ground;
    p.ink = p.accent_text = p.round = ink;
    p.ink_secondary = p.ink_faint = second_ink(c);
    p.ink_button = p.ink_sign = p.volume = clear(ink, 0.90f);
    p.ink_quiet = clear(ink, 0.75f);
    p.ink_off = clear(ink, 0.36f);
    p.accent = p.chosen = c.accent;
    p.round_pointed = mixer::mix(c.ground, ink, 0.86f);
    p.on_round_line = clear(c.ground, 0.30f);
    p.pill = p.row = clear(ink, row_share);
    p.pill_pointed = clear(ink, 0.18f);
    p.plate = clear(ink, 0.08f);
    p.plate_on = clear(ink, 0.12f);
    p.row_chosen = clear(ink, 0.06f);
    p.track = clear(ink, 0.24f);
    p.volume_rest = clear(ink, 0.25f);
    p.star = clear(ink, 0.38f);
    p.pane = clear(ink, 0.05f);
    p.bar_line = clear(ink, 0.14f);
    p.grip = clear(ink, 0.25f);
    p.scroll_bar = clear(ink, 0.45f);
    p.cover_tile = clear(ink, 0.09f);
    p.cover_sign = clear(ink, 0.45f);
    p.cover_edge = dark ? clear(white, 0.14f) : clear(black, 0.16f);
    p.shade = p.over_shade = clear(black, 0.34f);
    p.mark = clear(black, 0.78f);
    p.mark_ink = clear(white, 0.94f);
    p.mark_track = clear(white, 0.20f);
    p.play = clear(black, 0.58f);
    p.play_pointed = clear(black, 0.72f);
    p.play_track = clear(white, 0.30f);
    p.cover_dim = p.tile_dim = p.behind = clear(black, 0.45f);
    p.over = over_of(c);
    p.over_row = clear(ink, over_row_share);
    p.over_second = second_ink({p.over, ink, ink}, over_row_share);
    p.over_edge = clear(ink, 0.12f);
    p.device = clear(c.accent, 0.14f);
    p.device_edge = clear(c.accent, 0.28f);
    p.field = clear(ink, 0.09f);
    p.field_edge = clear(ink, 0.08f);
    p.field_line = clear(ink, 0.50f);
    p.fault = ink;
    p.wave_top = clear(ink, 0.12f);
    p.wave_foot = clear(ink, 0.04f);
    put_tile(p, std::nullopt);
    return p;
}

} // namespace

paints desktop_paints() {
    auto of = [](int index) {
        const COLORREF c = GetSysColor(index);
        return colour::from_rgb(GetRValue(c), GetGValue(c), GetBValue(c));
    };
    const colour ground = of(COLOR_WINDOW), ink = of(COLOR_WINDOWTEXT), chosen = of(COLOR_HIGHLIGHT);
    paints p;
    p.ground = p.bar = p.cover_tile = p.over = p.device = p.field = p.mark = p.play = p.play_pointed = p.cover_dim = p.tile = ground;
    p.behind = p.tile_dim = clear(ground, 0.5f);
    p.ink = p.ink_secondary = p.over_second = p.ink_faint = p.ink_button = p.ink_sign = p.ink_quiet = p.chosen = p.star = p.mark_ink = p.fault = p.tile_ink = p.tile_second = ink;
    p.over_edge = p.device_edge = p.bar_line = p.grip = p.scroll_bar = p.cover_sign = p.cover_edge = p.field_edge = p.field_line = p.tile_edge = ink;
    p.ink_off = p.track = p.volume_rest = p.mark_track = p.play_track = p.wave_top = p.wave_foot = of(COLOR_GRAYTEXT);
    p.accent = p.accent_text = p.round = p.round_pointed = p.volume = chosen;
    p.on_accent = p.on_round = of(COLOR_HIGHLIGHTTEXT);
    p.plate = p.plate_on = p.row = p.row_chosen = p.over_row = p.pill = p.pill_pointed = clear(chosen, 0.35f);
    p.on_round_line = clear(ground, 0.4f);
    return p;
}

const cover_palette standard_playing{
    colour::exactly({0.086f, 0.09f, 0.102f}), colour::exactly({0.95f, 0.95f, 0.96f}), colour::exactly({0.62f, 0.76f, 1})};

bool high_contrast() {
    HIGHCONTRASTW h{.cbSize = sizeof h};
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof h, &h, 0) && (h.dwFlags & HCF_HIGHCONTRASTON);
}

bool windows_is_light() {
    DWORD light = 0, size = sizeof light;
    const LSTATUS read = RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme",
        RRF_RT_REG_DWORD, nullptr, &light, &size);
    return read == ERROR_SUCCESS && light;
}

paints neutral_paints(bool light) {
    if (high_contrast()) return desktop_paints();
    paints p = made_of(light ? neutral_light : neutral_dark);
    if (light) p.field = white;
    p.fault = mixer::of(light ? 0xB3261E : 0xFF99A4);
    return p;
}

paints page_paints(const cover_palette& of) {
    if (high_contrast()) return desktop_paints();
    cover_palette c = of;
    // On a middle grey neither black nor white can be read well.
    const colour away = is_dark(c) ? black : white;
    for (int percent = 1; percent <= 100 && contrast_of(c.ground, c.ink) < least_contrast; ++percent) c.ground = mixer::mix(of.ground, away, static_cast<float>(percent) / 100);
    while (contrast_of(c.accent, c.ground) < 3) c.accent = mixer::mix(c.accent, c.ink, 0.12f); // the ink has more
    return made_of(c);
}

paints now_playing_paints(const cover_palette& c) {
    if (high_contrast()) return desktop_paints();
    paints p = made_of(c);
    p.accent_text = p.accent; // the names there have it
    p.shade = clear(black, 0.42f);
    return p;
}

void put_tile(paints& on, const std::optional<cover_palette>& playing) {
    if (high_contrast()) return;
    on.tile = playing ? playing->ground : on.cover_tile;
    on.tile_ink = playing ? playing->ink : on.ink;
    on.tile_second = playing ? second_ink(*playing) : on.ink_secondary;
    on.tile_edge = clear(on.tile_ink, 0.12f);
}

paints on_over(const paints& p) {
    paints made = p;
    made.ground = p.over;
    made.accent_text = p.ink;
    made.ink_secondary = made.ink_faint = p.over_second;
    made.plate = made.row = p.over_row;
    return made;
}

caption_colours caption_of(const paints& p) {
    return {mixer::win32(p.ground), mixer::win32(p.ink), mixer::brightness(p.ground) < mixer::brightness(p.ink)};
}

COLORREF line_of(const paints& p) { return mixer::win32(mixer::over(p.over, p.over_edge)); }

field_colours field_of(const paints& p) {
    const auto on = [](colour ground, colour ink) { return mixer::win32(mixer::over(ground, ink)); };
    const colour ground = mixer::over(p.ground, p.field);
    return {mixer::win32(ground), on(ground, p.ink), on(ground, p.ink_secondary)};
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
