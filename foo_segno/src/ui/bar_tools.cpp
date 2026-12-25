#include "ui/bar_tools.h"

#include "look/measures.h"
#include "ui/frame_layout.h"

namespace segno {

using namespace measure;

void bar_tools::lay(const rect& all) {
    const auto l = lay_out_bar(all, {});
    m_buttons[menu].at = l.tools[static_cast<size_t>(tool::menu)];
    m_buttons[show_queue].at = l.tools[static_cast<size_t>(tool::show_queue)];
    place({m_buttons.front().at.left, all.top, m_buttons.back().at.right, all.bottom});
}

void bar_tools::draw(painter& p, const paints& c) {
    constexpr wchar_t sign_menu = 0xE700, sign_queue = 0xE90D;
    draw_plate(p, c, menu, false);
    p.icon(sign_menu, centre(m_buttons[menu].at), sign, c.ink_button);
    draw_plate(p, c, show_queue, m_queue_open);
    p.icon(sign_queue, centre(m_buttons[show_queue].at), sign, m_queue_open ? c.ink : c.ink_button);
}

} // namespace segno
