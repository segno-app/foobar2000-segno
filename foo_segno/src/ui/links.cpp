#include "ui/links.h"

#include "look/measures.h"

#include <utility>

namespace segno {

void links::show(credit names) {
    m_names.clear();
    m_links.clear();
    m_pointed = m_down = -1;
    float x = 0;
    for (auto& n : names) {
        const float wide = m_tools.paint.text_width(m_font, n.text);
        if (!n.artist_id.empty()) m_links.push_back(m_names.size());
        m_names.push_back({std::move(n), x, x + wide});
        x += wide;
    }
}

void links::lay(float left, float top, float most, float high) {
    place(at(left, top, m_names.empty() ? 0 : std::min(most, m_names.back().right + 1), high));
}

int links::find(point at) const {
    if (inside(area(), at))
        for (size_t i = 0; i < m_links.size(); ++i)
            if (const auto& n = m_names[m_links[i]]; at.x - area().left >= n.left && at.x - area().left < n.right) return static_cast<int>(i);
    return -1;
}

bool links::press(point at, mouse_press) {
    m_down = find(at);
    return m_down >= 0;
}

void links::release(point at) {
    if (const int down = std::exchange(m_down, -1); down >= 0 && find(at) == down) m_open(m_names[m_links[static_cast<size_t>(down)]].of);
}

bool links::key(const key_press& k) {
    if (!k.plain() || (k.code != VK_RETURN && k.code != VK_SPACE)) return false;
    use(focused());
    return true;
}

rect links::place_of(int link) const {
    const rect& r = area();
    const auto& n = m_names[m_links[static_cast<size_t>(link)]];
    return {r.left + n.left, r.top, std::min(r.right, r.left + n.right), r.bottom};
}

spoken links::told(int stop, int) const {
    const credit_part& of = m_names[m_links[static_cast<size_t>(stop)]].of;
    return {.is = spoken::role::link, .id = of.artist_id, .name = of.text, .at = place_of(stop)};
}

void links::draw(painter& p, const paints& c) {
    const rect& r = area();
    const auto& words = m_ink == ink::accent ? c.accent_text : c.ink_secondary;
    for (const auto& n : m_names) {
        const float left = r.left + n.left;
        if (left < r.right) p.text(m_font, n.of.text, {left, r.top, std::min(r.right, left + n.right - n.left + 1), r.bottom}, words);
    }
    if (m_pointed >= 0) {
        const rect at = place_of(m_pointed);
        p.box({at.left, at.bottom - 4, at.right, at.bottom - 3}, 0, words);
    }
    if (stop() >= 0) p.edge(grown(place_of(stop()), 3), measure::corner, measure::focus_line, c.ink);
}

} // namespace segno
