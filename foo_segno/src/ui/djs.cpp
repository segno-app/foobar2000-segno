#include "ui/djs.h"

#include "look/measures.h"

#include <cmath>

namespace segno {

using namespace measure;

float dj_words(const page_tools& t) {
    const auto& now = t.segno.live().dj;
    return now && !now->name.empty() ? std::min(dj_name, std::ceil(t.paint.text_width(type::body, now->name))) + device_gap : 0;
}

void draw_dj(painter& p, enum dj::sign s, point middle, const colour& c) {
    constexpr wchar_t heart = 0xEB51, bolt = 0xE945;
    // The icon font has neither of these. On a field of 16.
    static constexpr point sparkle[] = {{8, 0}, {8, 4.5f}, {11.5f, 8}, {16, 8}, {11.5f, 8}, {8, 11.5f}, {8, 16}, {8, 11.5f}, {4.5f, 8}, {0, 8}, {4.5f, 8}, {8, 4.5f}, {8, 0}};
    static constexpr point leaf[] = {{8, 8}, {8, 8}, {1.5f, 14.5f}, {1.5f, 14.5f}, {1.5f, 6.5f}, {6.5f, 1.5f}, {14.5f, 1.5f}, {14.5f, 9.5f}, {9.5f, 14.5f}, {1.5f, 14.5f}};
    const point from{middle.x - 8, middle.y - 8};
    switch (s) {
    case dj::sign::heart: return p.icon(heart, middle, sign, c);
    case dj::sign::bolt: return p.icon(bolt, middle, sign, c);
    case dj::sign::sparkle: return p.sign(sparkle, from, 0, c);
    case dj::sign::leaf: return p.sign(leaf, from, 1.4f, c);
    default: // a dot with waves to both sides
        p.disc(middle, 1.75f, c);
        for (const float radius : {4.f, 7.2f})
            for (const float turn : {0.125f, 0.625f}) p.ring(middle, radius, 1.5f, 0.25f, c, turn);
    }
}

flyout_look dj_list::look() { return {.head = L"DJ", .below = L"Let Segno’s DJ pick your music, one album at a time.", .wide = djs_wide, .row = dj_row, .picture = dj_picture}; }

void dj_list::load(service::life l, std::function<void()> changed) {
    m_tools.segno.djs(l, m_tools.answers<std::vector<dj>>(l, [this, changed = std::move(changed)](answer<std::vector<dj>> a) {
        m_failed = !a.value;
        if (a.value) m_all = std::move(*a.value);
        changed();
    }));
}

flyout_content dj_list::content() const {
    auto& s = m_tools.segno;
    flyout_content all;
    if (m_failed && m_all.empty()) all.note = L"Segno could not load the DJs.";
    for (const dj& one : m_all) {
        const bool plays = s.live().dj && s.live().dj->id == one.id;
        flyout_row row{.id = one.id, .words = one.name, .below = one.about, .run = [&s, id = one.id] { s.play_dj(id); }};
        row.picture = [sign = one.sign, plays](painter& p, const paints& c, const rect& r) {
            p.box(at(r.left, centre(r).y - dj_picture / 2, dj_picture, dj_picture), corner, c.plate);
            draw_dj(p, sign, centre(r), plays ? c.accent : c.ink_button);
        };
        row.lit = row.checked = plays;
        all.rows.push_back(std::move(row));
    }
    return all;
}

} // namespace segno
