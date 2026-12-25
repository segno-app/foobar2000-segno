#include "ui/palettes.h"

#include "look/cover_colours.h"

namespace segno {

static bool failed(const std::pair<const std::string, palettes::answer_for>& one) { return !one.first.empty() && one.second.answered && !one.second.colours; }

const palettes::answer_for& palettes::of(const cover_id& cover) {
    const auto [at, fresh] = m_all.try_emplace(cover.id);
    if (fresh)
        m_tools.segno.cover(cover, cover_colours_side, m_tools.alive, m_tools.answers<std::vector<uint32_t>>(m_tools.alive, [this, id = cover.id](answer<std::vector<uint32_t>> a) {
            m_all[id] = {true, a.value ? std::optional(cover_colours(*a.value)) : std::nullopt};
            m_came();
        }));
    return at->second;
}

void palettes::forget_failed(const cover_id& cover) {
    std::erase_if(m_all, [&](const auto& one) { return one.first == cover.id && failed(one); });
}

void palettes::try_again() {
    std::erase_if(m_all, failed);
    m_came();
}

} // namespace segno
