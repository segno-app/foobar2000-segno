#include "ui/stars.h"

#include "look/measures.h"

#include <utility>

namespace segno {

using namespace measure;

constexpr int count = 5;

float stars::wide() { return count * star + (count - 1) * star_gap; }

void stars::show(std::string album_id, int rating) {
    if (album_id != m_album) m_down = m_pointed = 0; // what was pressed or pointed at was the other one's
    m_album = std::move(album_id);
    m_rating = rating;
}

int stars::star_at(point p) const {
    if (m_album.empty() || !inside(area(), p)) return 0;
    return std::clamp(static_cast<int>((p.x - area().left + star_gap / 2) / (star + star_gap)) + 1, 1, count);
}

bool stars::press(point at, mouse_press) {
    m_down = star_at(at);
    return m_down > 0;
}

void stars::release(point at) {
    if (const int down = std::exchange(m_down, 0); down && star_at(at) == down) rate(down == m_rating ? 0 : down);
}

void stars::rate(int rating) {
    const int was = std::exchange(m_rating, rating); // shown at once; when it fails, the service says what it is
    m_tools.segno.rate(m_album, rating, was);
}

bool stars::key(const key_press& k) {
    if (!k.plain() || (k.code != VK_LEFT && k.code != VK_RIGHT)) return false;
    const int to = std::clamp(m_rating + (k.code == VK_RIGHT ? 1 : -1), 0, count);
    if (to != m_rating) rate(to);
    return true;
}

spoken stars::told(int, int) const {
    const std::wstring value = m_rating ? std::to_wstring(m_rating) + L" of " + std::to_wstring(count) : L"None";
    return {.is = spoken::role::slider, .id = m_album, .name = L"Album rating", .at = area(), .value = value, .now = static_cast<double>(m_rating), .most = count, .step = 1};
}

static void draw_stars(painter& p, const paints& c, const rect& r, int shown, const colour& rest) {
    constexpr wchar_t full = 0xE735, empty = 0xE734;
    for (int i = 0; i < count; ++i) {
        const point m{r.left + star / 2 + static_cast<float>(i) * (star + star_gap), centre(r).y};
        p.icon(i < shown ? full : empty, m, star, i < shown ? c.accent : rest);
    }
}

void stars::draw_rating(painter& p, const paints& c, const rect& r, int rating) { draw_stars(p, c, r, rating, c.star); }

void stars::draw(painter& p, const paints& c) {
    if (m_album.empty()) return;
    draw_stars(p, c, area(), m_pointed ? m_pointed : m_rating, m_pointed ? c.ink_secondary : c.star);
    if (stop() == 0) p.edge(grown(area(), 4), corner, focus_line, c.ink);
}

} // namespace segno
