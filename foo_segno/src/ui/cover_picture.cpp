#include "ui/cover_picture.h"

#include "look/measures.h"

#include <utility>

namespace segno {

using namespace measure;

cover_face face_of(const playlist& l) { return {.cover = l.cover, .four = l.cover.id.empty() && l.mosaic.size() >= 4 ? l.mosaic : std::vector<cover_id>{}}; }
cover_face face_of(const artist& a) { return {.cover = a.cover, .round = true}; }

cover_face own_face_of(const artist& a, bool known) { return {.cover = a.cover, .without = known ? missing::artist : missing::unknown}; }

static void draw_one(painter& p, const paints& c, const rect& r, pictures& covers, const cover_face& face) {
    const cover_id& id = face.cover;
    const auto found = covers.find(id, width(r));
    const bool on_its_way = !id.id.empty() && !found.failed && face.without != missing::music;
    const missing without = on_its_way ? missing::unknown : face.without;
    if (found.seen < 1 && !id.generated) draw_cover(p, c, r, nullptr, false, without);
    const painter::moved coming(p, found.seen, 0, 0);
    draw_cover(p, c, r, found.bits, id.generated, without);
}

// As a picture with corners that make it a circle.
static void draw_round(painter& p, const paints& c, const rect& r, pictures& covers, const cover_id& id) {
    const auto found = covers.find(id, width(r));
    if (!found.bits || found.seen < 1) draw_no_artist(p, c, r);
    if (found.bits) {
        const painter::moved coming(p, found.seen, 0, 0);
        p.picture(found.bits, r, width(r) / 2);
    }
    p.edge(r, width(r) / 2, p.hairline(), c.cover_edge);
}

static void draw_four(painter& p, const paints& c, const rect& r, pictures& covers, const std::vector<cover_id>& four) {
    const float half = width(r) / 2, corner_of_it = cover_corner(width(r));
    p.box(r, corner_of_it, c.cover_tile);
    for (int i = 0; i < 4; ++i) {
        const auto found = covers.find(four[static_cast<size_t>(i)], half);
        if (!found.bits) continue;
        const painter::moved coming(p, found.seen, 0, 0);
        p.picture(found.bits, at(r.left + static_cast<float>(i % 2) * half, r.top + static_cast<float>(i / 2) * half, half, half), corner_of_it, r);
    }
    p.edge(r, corner_of_it, p.hairline(), c.cover_edge);
}

void draw_picture(painter& p, const paints& c, const rect& r, pictures& covers, const cover_face& face) {
    if (face.round) draw_round(p, c, r, covers, face.cover);
    else if (face.four.size() >= 4) draw_four(p, c, r, covers, face.four);
    else draw_one(p, c, r, covers, face);
}

void draw_cover_focus(painter& p, const paints& c, const rect& r, bool round) {
    p.edge(grown(r, cover_focus_away), (round ? width(r) / 2 : cover_corner(width(r))) + cover_focus_away, focus_line, c.ink);
}

void steady_cover::draw(painter& p, const paints& c, const rect& r, pictures& covers, const cover_face& face) {
    if (!face.four.empty()) return draw_picture(p, c, r, covers, face);
    const cover_id& now = face.cover;
    const auto next = covers.find(now, width(r)); // asks for it
    if (now != m_shown && (next.bits || now.id.empty())) m_before = std::exchange(m_shown, now);
    const auto shown = covers.find(m_shown, width(r));
    if (shown.seen < 1) {
        if (auto* const before = m_before.id.empty() ? nullptr : covers.find(m_before, width(r)).bits) draw_cover(p, c, r, before, m_before.generated);
        else if (!m_shown.generated) draw_cover(p, c, r, nullptr, false);
    }
    const painter::moved coming(p, shown.seen, 0, 0);
    draw_cover(p, c, r, shown.bits, m_shown.generated);
}

} // namespace segno
