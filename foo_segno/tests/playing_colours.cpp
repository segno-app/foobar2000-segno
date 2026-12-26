#include "bench.h"
#include "look/colours.h"
#include "look/cover_colours.h"
#include "stand_in.h"
#include "test.h"
#include "ui/album_view.h"

#include <algorithm>
#include <ranges>
#include <vector>

using namespace segno;

namespace {

struct known {
    const char* cover;
    uint32_t ground, ink, accent;
};
// The invented covers and what their colours have to be. A step of 1 for each part is left to how Windows draws the pictures.
constexpr known covers[] = {{"light", 0xC6D6DA, 0x151617, 0xC94A2C}, {"red", 0xCA4A2B, 0xFCF6F4, 0xFFC888}, {"green", 0xE1DBB4, 0x181713, 0x2B6348},
    {"00", 0x1E2832, 0xF3F4F4, 0xE0763C}, {"04", 0x3B2D20, 0xF5F4F4, 0xB89A74}, {"05", 0x2C1B17, 0xF4F3F3, 0x9E6350}, {"08", 0x171C20, 0xF3F3F3, 0xE8ECEE},
    {"11", 0x95BAE3, 0x101318, 0x2F55A0}, {"15", 0x241E2E, 0xF4F3F4, 0x9B78A3}, {"19", 0xB4B4B4, 0x131313, 0xA73629}, {"23", 0x15223A, 0xF3F4F5, 0x597AB3}};

bool same(const colour& c, uint32_t rgb, float by = 1) {
    const auto v = c.d2d();
    const auto part = [&](float has, int shift) { return near_to(255 * has, static_cast<float>(rgb >> shift & 255), by + 0.5f); };
    return part(v.r, 16) && part(v.g, 8) && part(v.b, 0);
}
cover_palette of_one(uint32_t rgb) { return cover_colours(std::vector<uint32_t>(1000, 0xFF000000 | rgb)); }

} // namespace

TEST(cover_known, "FB-UI-03: the ground is a cover's main colour, light or dark, and the accent its most telling other one") {
    for (const known& k : covers) {
        const auto c = cover_colours(invented_cover(k.cover, cover_colours_side));
        CHECK(same(c.ground, k.ground) && same(c.ink, k.ink) && same(c.accent, k.accent));
    }
}

TEST(cover_of_one_colour, "FB-UI-03: a grey, a black and a white cover, which have no other colour, give their ink as the accent") {
    for (const known& k : {known{"", 0x7A7A7A, 0x0D0D0D, 0x0D0D0D}, {"", 0x090909, 0xF2F2F2, 0xF2F2F2}, {"", 0xF4F4F4, 0x1A1A1A, 0x1A1A1A}}) {
        const auto c = of_one(k.ground == 0x7A7A7A ? 0x808080 : k.ground == 0x090909 ? 0 : 0xFFFFFF);
        CHECK(same(c.ground, k.ground, 0) && same(c.ink, k.ink, 0) && c.accent == c.ink);
    }
}

TEST(cover_no_picture, "Without a picture Now Playing has its standard colours") { CHECK(cover_colours({}) == standard_playing); }

TEST(over_the_cover, "FB-UI-05: a menu or a flyout over Now Playing is lighter than its ground, over a light cover too") {
    CHECK(same(now_playing_paints(of_one(0)).over, 0x222222) && same(now_playing_paints(of_one(0xFFFFFF)).over, 0xFAFAFA));
}

TEST(paint_table, "FB-UI-02, FB-UI-03: every paint is a share of the ink, by the same rules on a neutral and on a coloured page") {
    const paints dark = neutral_paints(false), light = neutral_paints(true), blue = page_paints(cover_colours(invented_cover("23", cover_colours_side)));
    CHECK(same(dark.ground, 0x16171A, 0) && same(dark.ink, 0xF2F2F5, 0) && same(light.ground, 0xE9EAED, 0) && same(light.ink, 0x17181B, 0));
    CHECK(same(blue.ground, 0x15223A) && same(blue.ink, 0xF3F4F5) && same(blue.accent, 0x597AB3));
    const auto strength = [](const colour& of) { return std::lround(of.d2d().a * 100); };
    const auto of_ink = [](const colour& c, const paints& p) { return colour::exactly(c.d2d()) == p.ink; };
    for (const paints* const p : {&dark, &light, &blue}) {
        const std::pair<const colour*, int> shares[] = {{&p->ink_button, 90}, {&p->ink_sign, 90}, {&p->volume, 90}, {&p->ink_quiet, 75}, {&p->ink_off, 36}, {&p->pill, 10}, {&p->pill_pointed, 18},
            {&p->plate, 8}, {&p->plate_on, 12}, {&p->row, 10}, {&p->row_chosen, 6}, {&p->track, 24}, {&p->volume_rest, 25}, {&p->star, 38}, {&p->pane, 5}, {&p->bar_line, 14}, {&p->grip, 25},
            {&p->scroll_bar, 45}, {&p->cover_tile, 9}, {&p->cover_sign, 45}, {&p->over_row, 6}, {&p->over_edge, 12}, {&p->field_edge, 8}, {&p->field_line, 50}, {&p->wave_top, 12}, {&p->wave_foot, 4}};
        for (const auto& [paint, percent] : shares) CHECK(of_ink(*paint, *p) && strength(*paint) == percent);
        CHECK(p->accent_text == p->ink && p->round == p->ink && p->chosen == p->accent);
        CHECK(p->bar == p->ground && p->on_accent == p->ground && p->on_round == p->ground);
        CHECK(strength(p->mark) == 78 && strength(p->play) == 58 && strength(p->play_pointed) == 72 && strength(p->cover_dim) == 45 && strength(p->tile_dim) == 45 && strength(p->behind) == 45);
        CHECK(strength(p->shade) == 34 && strength(p->over_shade) == 34 && strength(p->device) == 14 && strength(p->device_edge) == 28);
    }
    CHECK(dark.accent == dark.ink && light.accent == light.ink); // only covers have colour
    CHECK(strength(dark.cover_edge) == 14 && same(dark.cover_edge, 0xFFFFFF) && strength(light.cover_edge) == 16 && same(light.cover_edge, 0));
    CHECK(strength(dark.field) == 9 && strength(blue.field) == 9 && same(light.field, 0xFFFFFF));
    CHECK(same(dark.fault, 0xFF99A4) && same(light.fault, 0xB3261E) && blue.fault == blue.ink);
    const paints playing = now_playing_paints(standard_playing), over = on_over(playing);
    CHECK(strength(playing.shade) == 42 && playing.accent_text == playing.accent && over.accent_text == playing.ink);
}

TEST(words_readable, "FB-UI-03: on every cover's page words have 4.5 : 1, on a row and a pill there 3 : 1, in menus 4.5 : 1, and only a page's ground gives way for it") {
    const auto on = [](const D2D1_COLOR_F& ground, const colour& ink) {
        const auto i = ink.d2d();
        return D2D1_COLOR_F{lerp(ground.r, i.r, i.a), lerp(ground.g, i.g, i.a), lerp(ground.b, i.b, i.a), 1};
    };
    const auto of_words = [&](const D2D1_COLOR_F& ground, const colour& ink) { return contrast(on(ground, ink), ground); };
    CHECK(std::lround(page_paints({cover_palette{.ground = colour::from_rgb(0xAB, 0x2F, 0x20), .ink = colour::from_rgb(0xFB, 0xF4, 0xF4)}}).ink_secondary.d2d().a * 100) == 91);
    CHECK(std::lround(neutral_paints(false).ink_secondary.d2d().a * 100) == 75);
    float ground_least = 21, plate_least = 21, second_least = 21, menu_least = 21, menu_second = 21, accent_least = 21, playing_least = 21;
    int moved = 0;
    for (uint32_t i = 0; i < 12 * 12 * 12; ++i) {
        const auto part = [&](uint32_t n) { return n % 12 * 255 / 11; };
        // A cover of one colour, with some of another one that its accent comes from.
        std::vector<uint32_t> pixels(100, part(i) << 16 | part(i / 12) << 8 | part(i / 144));
        std::ranges::fill(std::views::take(pixels, 20), part(i * 7 + 5) << 16 | part(i / 12 + 4) << 8 | part(i / 5));
        const cover_palette of = cover_colours(pixels);
        const paints page = page_paints(of), playing = now_playing_paints(of);
        CHECK(playing.ground == of.ground && playing.ink == of.ink && playing.accent == of.accent);
        const bool readable = contrast(of.ground.d2d(), of.ink.d2d()) >= 4.5f;
        CHECK((page.ground == of.ground) == readable);
        moved += !readable;
        const auto ground = page.ground.d2d(), row = on(ground, page.row);
        ground_least = std::min({ground_least, of_words(ground, page.ink), of_words(ground, page.ink_secondary)});
        plate_least = std::min({plate_least, of_words(row, page.ink), of_words(on(ground, page.pill_pointed), page.ink)});
        second_least = std::min(second_least, of_words(row, page.ink_secondary) - std::min(4.5f, of_words(row, page.ink)));
        accent_least = std::min(accent_least, of_words(ground, page.accent));
        playing_least = std::min(playing_least, of_words(playing.ground.d2d(), playing.ink));
        for (const paints& under : {page, playing}) {
            const paints menu = on_over(under);
            const auto entry = on(menu.ground.d2d(), menu.row);
            menu_least = std::min({menu_least, of_words(menu.ground.d2d(), menu.ink), of_words(entry, menu.ink)});
            menu_second = std::min({menu_second, of_words(menu.ground.d2d(), menu.ink_secondary), of_words(entry, menu.ink_secondary)});
        }
    }
    CHECK(moved > 0 && ground_least >= 4.5f && plate_least >= 3 && accent_least >= 3);
    CHECK(second_least >= -0.001f); // as strong as the ink where that has less
    CHECK(menu_least >= 4.5f && menu_second >= 4.5f);
    CHECK(playing_least > 3.9f); // as its colours are
}

TEST(high_contrast_paints, "REQ-COL-08: with the desktop's own colours the tile's cover stays visible under the pointer, and what is second in a menu is not fainter") {
    const paints c = desktop_paints();
    CHECK(c.tile_dim.d2d().a < 1 && on_over(c).ink_secondary == c.ink);
}

TEST(server_window_colors, "Contract 6.9: when Segno serves windowColors they are used directly without computing from pixels; older servers fall back") {
    const window_colors custom{.light = true, .ground = {0xF3, 0xE6, 0x00}, .ink = {0x19, 0x18, 0x00}, .accent = {0xD5, 0x16, 0x75}};
    bench b;
    b.segno.done.clear();
    // Play an album whose cover has server windowColors.
    const std::string cov4 = b.segno.all[4].cover.id;
    b.segno.server_colors[cov4] = custom;
    b.segno.start(4, 0, 0, true);
    b.segno.tell(change::live);
    b.settle();
    CHECK(b.segno.count("windowColors " + cov4) == 1);
    CHECK(b.segno.count("cover " + cov4 + " 192") == 0);
    b.f.show_now_playing(true);
    b.settle();
    CHECK(same(b.f.colours().ground, 0xF3E600, 0) && same(b.f.colours().ink, 0x191800, 0) && same(b.f.colours().accent, 0xD51675, 0));

    // When Segno does not serve windowColors (older server -> gone), palettes falls back to pixels.
    b.f.show_now_playing(false);
    b.segno.done.clear();
    b.segno.colours = stand_in::mood::gone;
    const std::string cov5 = b.segno.all[5].cover.id;
    b.segno.start(5, 0, 0, true);
    b.segno.tell(change::live);
    b.settle();
    CHECK(b.segno.count("windowColors " + cov5) == 1 && b.segno.count("cover " + cov5 + " 192") == 1);

    // When an album payload already carries windowColors, opening its page uses them without asking for windowColors or cover pixels.
    b.segno.done.clear();
    album with_colors = b.segno.all[6];
    with_colors.colors = window_colors{.light = false, .ground = {0x10, 0x20, 0x30}, .ink = {0xF0, 0xF1, 0xF2}, .accent = {0x70, 0x90, 0xB0}};
    b.segno.all[6].colors = with_colors.colors;
    b.f.open(std::make_unique<album_view>(b.f.tools(), with_colors));
    b.settle();
    CHECK(b.segno.count("windowColors " + with_colors.cover.id) == 0 && b.segno.count("cover " + with_colors.cover.id + " 192") == 0);
    CHECK(same(b.f.colours().ground, 0x102030, 0) && same(b.f.colours().ink, 0xF0F1F2, 0));
}

TEST(page_paints_low_contrast_server_colors, "FB-UI-03: pathological low-contrast server windowColors finish and keep a readable accent") {
    for (const cover_palette bad : {
             cover_palette{colour::from_rgb(0xFF, 0xFF, 0xFF), colour::from_rgb(0xFF, 0xFF, 0xFF), colour::from_rgb(0xFF, 0xFF, 0xFF)},
             cover_palette{colour::from_rgb(0x01, 0x01, 0x01), colour::from_rgb(0x02, 0x02, 0x02), colour::from_rgb(0x01, 0x01, 0x01)},
             cover_palette{colour::from_rgb(0x80, 0x80, 0x80), colour::from_rgb(0x80, 0x80, 0x80), colour::from_rgb(0x80, 0x80, 0x80)},
         }) {
        const paints p = page_paints(bad);
        CHECK(contrast(p.accent.d2d(), p.ground.d2d()) >= 3.f);
    }
}
