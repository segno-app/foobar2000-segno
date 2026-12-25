#include "look/colours.h"
#include "look/cover_colours.h"
#include "stand_in.h"
#include "test.h"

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
now_playing_colours of_one(uint32_t rgb) { return cover_colours(std::vector<uint32_t>(1000, 0xFF000000 | rgb)); }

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

TEST(cover_no_picture, "Without a picture Now Playing has its standard colours") { CHECK(cover_colours({}) == standard_now_playing); }

TEST(over_the_cover, "FB-UI-05: a menu or a flyout over Now Playing is lighter than its ground, over a light cover too") {
    CHECK(same(now_playing_paints(of_one(0)).over, 0x222222) && same(now_playing_paints(of_one(0xFFFFFF)).over, 0xFAFAFA));
}
