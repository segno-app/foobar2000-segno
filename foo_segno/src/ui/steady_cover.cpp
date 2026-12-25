#include "ui/steady_cover.h"

#include "draw/cover.h"

#include <utility>

namespace segno {

void steady_cover::draw(painter& p, const paints& c, const rect& r, pictures& covers, const cover_id& now) {
    const auto next = covers.find(now, width(r)); // asks for it
    if (now != m_shown && (next.bits || now.id.empty())) m_before = std::exchange(m_shown, now);
    const auto shown = covers.find(m_shown, width(r));
    if (shown.seen < 1) draw_cover(p, c, r, m_before.id.empty() ? nullptr : covers.find(m_before, width(r)).bits, true);
    const painter::moved coming(p, shown.seen, 0, 0);
    draw_cover(p, c, r, shown.bits, !m_shown.generated);
}

} // namespace segno
