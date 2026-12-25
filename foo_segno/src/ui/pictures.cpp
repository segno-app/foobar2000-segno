#include "ui/pictures.h"

#include "look/measures.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace segno {
namespace {

constexpr std::array sizes{192, 320, 472, 960, 1440};
std::string key_of(const cover_id& id, int size) { return id.id + '@' + std::to_string(size); }

} // namespace

int pictures::size_for(float pixels) {
    for (const int s : sizes)
        if (pixels <= static_cast<float>(s)) return s;
    return sizes.back();
}

pictures::picture pictures::find(const cover_id& id, float side, int least) {
    if (id.id.empty()) return {};
    const int size = std::max(least, size_for(side * m_paint.scale()));
    const std::string key = key_of(id, size);
    if (auto* const bits = m_cache.find(m_paint, key)) {
        const auto coming = m_coming.find(key);
        return {bits, coming == m_coming.end() ? 1.f : coming->second};
    }
    if (const auto q = m_questions.find(key); q != m_questions.end()) q->second.wanted = true;
    else ask(id, size, key);
    for (size_t i = sizes.size(); i-- > 0;) // the largest is the best in its place
        if (auto* const bits = m_cache.find(m_paint, key_of(id, sizes[i]))) return {bits};
    return {.failed = m_questions[key].failed};
}

void pictures::ask(const cover_id& id, int size, const std::string& key) {
    const std::weak_ptr<const void> life = m_questions[key].life;
    m_segno.cover(id, size, life, [this, box = m_box, life, key, id](answer<std::vector<uint32_t>> a) {
        box->post(life, [this, key, id, a = std::move(a)] {
            if (!a.value) {
                m_questions[key].failed = true;
                return;
            }
            bool other = false; // is there already in another size: then nothing fades
            for (const int s : sizes) other |= m_cache.find(m_paint, key_of(id, s)) != nullptr;
            m_cache.add(m_paint, key, *a.value);
            if (!other) m_coming[key] = 0;
            m_questions.erase(key);
        });
    });
}

bool pictures::stands(const rect& r, const cover_face& face) {
    const rect all = m_paint.placed(r), seen = m_paint.on_panel(r);
    if (height(seen) >= height(all) / 2 && width(seen) >= width(all) / 2) m_shown.push_back({face, all});
    return !left_out(r, face);
}

// By where its middle is: between two frames a list can have scrolled a little.
bool pictures::left_out(const rect& r, const cover_face& face) const { return m_left_out && m_left_out->face == face && inside(m_left_out->at, centre(m_paint.placed(r))); }

void pictures::leave_out(std::optional<shown_cover> one, bool landed) {
    if (!one && landed && m_left_out) {
        m_landed = std::move(m_left_out);
        m_landed_seen = 0;
    } else if (one) {
        m_landed.reset();
        m_landed_seen = 1;
    }
    m_left_out = std::move(one);
}

float pictures::marks_seen(const rect& r, const cover_face& face) const {
    return m_landed && m_landed->face == face && inside(m_landed->at, centre(m_paint.placed(r))) ? m_landed_seen : 1.f;
}

std::optional<shown_cover> pictures::like(const cover_face& face, const rect& in, point near_to) const {
    std::optional<shown_cover> best;
    const auto away = [&](const shown_cover& s) { return std::hypot(centre(s.at).x - near_to.x, centre(s.at).y - near_to.y); };
    for (const auto& one : m_shown)
        if (one.face == face && inside(in, centre(one.at)) && (!best || away(one) < away(*best))) best = one;
    return best;
}

float pictures::step(passed t) {
    for (auto& [key, seen] : m_coming) seen = t.at_once ? 1.f : std::min(1.f, seen + t.seconds / measure::cover_fade);
    std::erase_if(m_coming, [](const auto& one) { return one.second >= 1; });
    if (m_landed) {
        m_landed_seen = t.at_once ? 1.f : std::min(1.f, m_landed_seen + t.seconds / measure::cover_fade);
        if (m_landed_seen >= 1) m_landed.reset();
    }
    return next_step(!m_coming.empty() || m_landed.has_value());
}

void pictures::drawn() {
    std::erase_if(m_questions, [](const auto& one) { return !one.second.wanted && !one.second.failed; });
    for (auto& [key, q] : m_questions) q.wanted = false;
}

void pictures::try_again() {
    std::erase_if(m_questions, [](const auto& one) { return one.second.failed; });
}

} // namespace segno
