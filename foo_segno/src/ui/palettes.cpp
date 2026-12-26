#include "ui/palettes.h"

#include "look/cover_colours.h"

namespace segno {

static bool failed(const std::pair<const std::string, palettes::answer_for>& one) { return !one.first.empty() && one.second.answered && !one.second.colours; }

const palettes::answer_for& palettes::of(const cover_id& cover) {
    if (cover.id.empty()) {
        static const answer_for none{true, std::nullopt};
        return none;
    }
    const auto [at, fresh] = m_all.try_emplace(cover.id);
    if (fresh)
        m_tools.segno.window_colors(cover.id, m_tools.alive, m_tools.answers<window_colors>(m_tools.alive, [this, cover](answer<window_colors> a) {
            if (a.value) {
                m_all[cover.id] = {true, palette_of(*a.value)};
                return m_came();
            }
            if (a.gone) {
                // Servers without windowColors (or a cover whose colours are not computed): fall back to its pixels.
                return m_tools.segno.cover(cover, cover_colours_side, m_tools.alive, m_tools.answers<std::vector<uint32_t>>(m_tools.alive, [this, id = cover.id](answer<std::vector<uint32_t>> img) {
                    if (!m_all[id].colours) m_all[id] = {true, img.value ? std::optional(cover_colours(*img.value)) : std::nullopt};
                    m_came();
                }));
            }
            if (!m_all[cover.id].colours) m_all[cover.id] = {true, std::nullopt};
            m_came();
        }));
    return at->second;
}

void palettes::learn(const cover_id& cover, const std::optional<window_colors>& colors) {
    if (!cover.id.empty() && colors) m_all[cover.id] = {true, palette_of(*colors)};
}

void palettes::forget_failed(const cover_id& cover) {
    std::erase_if(m_all, [&](const auto& one) { return one.first == cover.id && failed(one); });
}

void palettes::try_again() {
    std::erase_if(m_all, failed);
    m_came();
}

} // namespace segno
