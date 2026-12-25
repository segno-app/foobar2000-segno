#include "ui/song_change.h"

#include "look/measures.h"

#include <algorithm>
#include <cmath>
#include <ranges>
#include <utility>

namespace segno {

using namespace measure;

float song_change::circle::radius(const rect& panel) const {
    return ease_in_out(std::min(t, 1.f)) * std::hypot(std::max(from.x - panel.left, panel.right - from.x), std::max(from.y - panel.top, panel.bottom - from.y));
}

void song_change::begin(playing_look to, point from, swing cover) {
    if (m_circles.size() == most) {
        m_under = std::move(m_circles.front().to);
        m_circles.erase(m_circles.begin());
    }
    m_circles.push_back({std::move(to), from});
    if (cover == swing::none) return;
    m_side = cover == swing::from_left ? -1.f : 1.f;
    m_cover.jump(0);
    m_cover.to = 1;
}

void song_change::finish() {
    if (!m_circles.empty()) m_under = std::move(m_circles.back().to);
    m_circles.clear();
    m_cover.jump(1);
}

bool song_change::step(passed t) {
    if (t.at_once) finish();
    for (auto& one : m_circles) one.t += t.seconds / song_circle;
    while (!m_circles.empty() && m_circles.front().t >= 1) {
        m_under = std::move(m_circles.front().to);
        m_circles.erase(m_circles.begin());
    }
    m_cover.step(t);
    return moves();
}

const playing_look& song_change::seen() const {
    for (const auto& one : m_circles | std::views::reverse)
        if (one.t > 0.5f) return one.to;
    return m_under;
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
