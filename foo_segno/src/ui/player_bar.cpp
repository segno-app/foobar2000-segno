#include "ui/player_bar.h"

#include "draw/cover.h"
#include "look/measures.h"

namespace segno {

void player_bar::place(const rect& area) {
    part::place(area);
    using namespace measure;
    m_buttons[0].at = at(area.left + margin, centre(area).y - player_cover / 2, player_cover, player_cover);
}

void player_bar::draw(painter& p, const paints& c) {
    p.box(area(), 0, c.bar);
    p.box(at(area().left, area().top, width(area()), 1), 0, c.bar_line);
    draw_cover(p, c, m_buttons[0].at, nullptr);
    draw_plate(p, c, 0, false);
}

} // namespace segno
