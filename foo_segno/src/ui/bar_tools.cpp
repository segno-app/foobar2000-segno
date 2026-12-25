#include "ui/bar_tools.h"

#include "look/measures.h"
#include "ui/djs.h"

namespace segno {

using namespace measure;

void bar_tools::lay(const rect& all) {
    const auto l = lay_out_bar(all, {}, dj_words(m_tools));
    for (size_t i = 0; i < l.tools.size(); ++i) m_buttons[i].at = l.tools[i];
    place({m_buttons.front().at.left, all.top, m_buttons.back().at.right, all.bottom});
}

void bar_tools::lay_row(float end, float middle, float apart, bool named) {
    const float side = std::min(button, apart), words = named ? dj_words(m_tools) : 0;
    for (int i = stops(); i-- > 0; end -= apart) {
        if (static_cast<tool>(i) == tool::dj) end -= words;
        m_buttons[i].at = at(end - side / 2, middle - side / 2, side + (static_cast<tool>(i) == tool::dj ? words : 0), side);
    }
    place({m_buttons.front().at.left, middle - side / 2, m_buttons.back().at.right, middle + side / 2});
}

std::wstring bar_tools::words_of(int index) const {
    switch (static_cast<tool>(index)) {
    case tool::menu: return L"Menu";
    case tool::dj: {
        const auto& now = m_tools.segno.live().dj;
        return now && !now->name.empty() ? L"DJ: " + now->name : L"DJ";
    }
    case tool::queues: return L"Queues";
    default: return L"Queue";
    }
}

spoken bar_tools::told(int stop, int row) const {
    spoken made = buttons::told(stop, row);
    if (static_cast<tool>(stop) == tool::show_queue) made.is = spoken::role::toggle, made.chosen = m_queue_open;
    return made;
}

void bar_tools::draw(painter& p, const paints& c) {
    constexpr wchar_t signs[] = {0xE700, 0, 0xE81E, 0xE90D};
    for (int i = 0; i < stops(); ++i) {
        const rect& r = m_buttons[i].at;
        const auto one = static_cast<tool>(i);
        const bool on = one == tool::show_queue && m_queue_open;
        draw_plate(p, c, i, on || m_held == one);
        const point middle{r.left + height(r) / 2, centre(r).y};
        if (one != tool::dj) {
            p.icon(signs[i], middle, sign, on ? c.ink : c.ink_button);
            continue;
        }
        draw_dj(p, dj::sign::waves, middle, c.ink_button);
        if (width(r) > height(r) && m_tools.segno.live().dj) p.text(type::body, m_tools.segno.live().dj->name, {r.left + button, r.top, r.right - device_gap, r.bottom}, c.ink_button);
    }
}

} // namespace segno
