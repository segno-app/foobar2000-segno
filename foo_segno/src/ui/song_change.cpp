#include "ui/song_change.h"

#include "look/measures.h"

#include <algorithm>
#include <utility>

namespace segno {

using namespace measure;

void song_change::begin(playing_look to, point from, swing cover) {
    m_looks.begin(std::move(to), from, {song_circle, ease_in_out});
    if (cover == swing::none) return;
    m_side = cover == swing::from_left ? -1.f : 1.f;
    m_cover.jump(0);
    m_cover.to = 1;
}

void song_change::finish() {
    m_looks.finish();
    m_cover.jump(1);
}

bool song_change::step(passed t) {
    m_looks.step(t);
    m_cover.step(t);
    return moves();
}

cover_pose song_change::coming() const {
    const float t = std::clamp(m_cover.x, 0.f, 1.f), rest = 1 - t;
    return {.aside = m_side * rest * 0.26f, .scale = 0.88f + 0.12f * t, .turn = -m_side * rest * 34, .strength = std::min(5 * t, 1.f)};
}

cover_pose song_change::leaving() const {
    const float t = std::clamp(m_cover.x, 0.f, 1.f);
    return {.aside = -m_side * t * 0.12f, .scale = 1 - 0.16f * t, .turn = m_side * t * 14, .strength = std::clamp(1.4f - 1.7f * t, 0.f, 1.f)};
}

} // namespace segno
