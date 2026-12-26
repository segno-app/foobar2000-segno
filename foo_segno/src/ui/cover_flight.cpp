#include "ui/cover_flight.h"

#include "look/measures.h"
#include "ui/cover_picture.h"

namespace segno {

using namespace measure;

void cover_flight::begin(const shown_cover& home, const shown_cover& large, colour home_shade, colour large_shade, float from) {
    if (!m_flies || !(m_small.face == home.face)) m_way.jump(from); // else it turns round
    m_small = home;
    m_large = large;
    m_small_shade = home_shade;
    m_large_shade = large_shade;
    m_flies = true;
}

void cover_flight::out(const shown_cover& from, const shown_cover& large, colour from_shade, colour large_shade) {
    begin(from, large, from_shade, large_shade, 0);
    m_way.go(1, cover_out, cover_out_damping);
}

void cover_flight::home(const shown_cover& to, const shown_cover& large, colour to_shade, colour large_shade) {
    begin(to, large, to_shade, large_shade, 1);
    m_way.go(0, cover_home);
}

void cover_flight::end(bool landed) {
    m_flies = false;
    m_covers.leave_out({}, landed);
}

void cover_flight::follow(const std::optional<shown_cover>& large) {
    if (!m_flies) return;
    if (m_way.to > 0) {
        if (!large || !(large->face == m_large.face)) return end(); // the page has learned of another cover
        m_large = *large;
    } else if (const auto now = m_covers.like(m_small.face, m_small.at, centre(m_small.at))) m_small = *now;
    m_covers.leave_out(m_way.to > 0 ? m_large : m_small);
}

bool cover_flight::step(passed t) {
    if (m_flies && !m_way.step(t)) end(m_way.to == 0);
    return m_flies;
}

rect cover_flight::place() const {
    const rect &a = m_small.at, &b = m_large.at;
    const float t = m_way.x;
    return {lerp(a.left, b.left, t), lerp(a.top, b.top, t), lerp(a.right, b.right, t), lerp(a.bottom, b.bottom, t)};
}

static float flight_corner(const shown_cover& s) {
    return s.face.round ? width(s.at) / 2 : s.face.cover.generated ? 0.f : cover_corner(width(s.at));
}

void cover_flight::draw_shade(painter& p) const {
    if (!m_flies) return;
    const rect r = place();
    const float t = std::clamp(m_way.x, 0.f, 1.f), round = lerp(flight_corner(m_small), flight_corner(m_large), t);
    const cover_shadow &a = m_small.shade, &b = m_large.shade;
    const auto paint = [&] {
        if (a.shown() && b.shown()) {
            const float ca = a.square ? 0.f : round, cb = b.square ? 0.f : round, soft = lerp(a.soft, b.soft, t);
            p.shadow(r, lerp(ca, cb, t), lerp(a.down, b.down, t), soft, mix_colour(m_small_shade, m_large_shade, t), shade_top * soft);
        } else if (b.shown() && t > 0) {
            const painter::moved strength(p, t, 0, 0);
            p.shadow(r, b.square ? 0.f : round, b.down, b.soft, m_large_shade, shade_top * b.soft);
        } else if (a.shown() && t < 1) {
            const painter::moved strength(p, 1 - t, 0, 0);
            p.shadow(r, a.square ? 0.f : round, a.down, a.soft, m_small_shade, shade_top * a.soft);
        }
    };
    const tilt by{m_large.by.across * t, m_large.by.down * t};
    if (by.across == 0 && by.down == 0) paint();
    else p.turned(centre(r), by, cover_away * width(r), paint);
}

void cover_flight::draw(painter& p, const paints& c) const {
    if (!m_flies) return;
    const rect r = place();
    const float t = std::clamp(m_way.x, 0.f, 1.f), round = lerp(flight_corner(m_small), flight_corner(m_large), t);
    const auto all = [&] { draw_flying(p, c, r, round, m_covers, m_large.face, width(m_large.at)); };
    const tilt by{m_large.by.across * t, m_large.by.down * t}; // one that leaned when it was clicked comes upright on its way
    if (by.across == 0 && by.down == 0) all();
    else p.turned(centre(r), by, cover_away * width(r), all);
}

} // namespace segno
