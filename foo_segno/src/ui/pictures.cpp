#include "ui/pictures.h"

#include "look/measures.h"

#include <array>

namespace segno {
namespace {

constexpr std::array sizes{96, 192, 320, 472, 960, 1440};
std::string key_of(const cover_id& id, int size) { return id.id + '@' + std::to_string(size); }

} // namespace

int pictures::size_for(float pixels) {
    for (const int s : sizes)
        if (pixels <= static_cast<float>(s)) return s;
    return sizes.back();
}

pictures::picture pictures::find(const cover_id& id, float side) {
    if (id.id.empty()) return {};
    const int size = size_for(side * m_paint.scale());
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

float pictures::step(passed t) {
    for (auto& [key, seen] : m_coming) seen = t.at_once ? 1.f : std::min(1.f, seen + t.seconds / measure::cover_fade);
    std::erase_if(m_coming, [](const auto& one) { return one.second >= 1; });
    return next_step(!m_coming.empty());
}

void pictures::drawn() {
    std::erase_if(m_questions, [](const auto& one) { return !one.second.wanted && !one.second.failed; });
    for (auto& [key, q] : m_questions) q.wanted = false;
}

void pictures::try_again() {
    std::erase_if(m_questions, [](const auto& one) { return one.second.failed; });
}

} // namespace segno
