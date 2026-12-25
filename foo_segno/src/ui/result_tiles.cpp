#include "ui/result_tiles.h"

#include "look/measures.h"
#include "ui/facts.h"
#include "ui/tiles.h"

#include <utility>

namespace segno {

using namespace measure;

void result_tiles::show(std::vector<result> all, bool best) {
    m_all = std::move(all);
    m_best = best;
    m_chosen = std::min(m_chosen, m_all.empty() ? 0 : m_all.size() - 1);
    m_pointed = m_pressed = -1;
}

size_t result_tiles::columns(float wide) { return static_cast<size_t>(std::clamp((wide + result_gap) / (result_least + result_gap), 1.f, 3.f)); }

float result_tiles::lay(float left, float top, float wide) {
    m_columns = columns(wide);
    m_wide = (wide - static_cast<float>(m_columns - 1) * result_gap) / static_cast<float>(m_columns);
    const auto rows = static_cast<float>((m_all.size() + m_columns - 1) / m_columns);
    const float high = rows * (result_high + result_row_gap);
    place({left, top, left + wide, top + high});
    return high;
}

rect result_tiles::place_of(size_t i) const {
    return at(area().left + static_cast<float>(i % m_columns) * (m_wide + result_gap), area().top + static_cast<float>(i / m_columns) * (result_high + result_row_gap), m_wide, result_high);
}

int result_tiles::find(point at) const {
    if (!inside(area(), at)) return -1;
    const auto column = static_cast<size_t>((at.x - area().left) / (m_wide + result_gap)), row = static_cast<size_t>((at.y - area().top) / (result_high + result_row_gap));
    const size_t i = row * m_columns + column;
    return column < m_columns && i < m_all.size() && inside(place_of(i), at) ? static_cast<int>(i) : -1;
}

bool result_tiles::press(point at, mouse_press) {
    m_pressed = find(at);
    m_drag.press(at, m_pressed >= 0 && m_do.drag_of ? std::optional(m_do.drag_of(static_cast<size_t>(m_pressed))) : std::nullopt);
    return m_pressed >= 0;
}

void result_tiles::release(point at) {
    const int down = std::exchange(m_pressed, -1);
    if (down < 0 || find(at) != down) return;
    m_chosen = static_cast<size_t>(down);
    m_do.open(m_chosen);
}

menu result_tiles::menu_at(std::optional<point> at) {
    const int of = at ? find(*at) : m_all.empty() ? -1 : static_cast<int>(m_chosen);
    return of < 0 ? menu{} : m_do.menu_of(static_cast<size_t>(of));
}

bool result_tiles::key(const key_press& k) {
    if (!k.plain() || m_all.empty()) return false;
    const size_t last = m_all.size() - 1;
    switch (k.code) {
    case VK_RETURN: m_do.open(m_chosen); return true;
    case VK_LEFT: m_chosen -= m_chosen > 0; return true;
    case VK_RIGHT: m_chosen += m_chosen < last; return true;
    case VK_UP:
        if (m_chosen < m_columns) return false; // the page scrolls
        m_chosen -= m_columns;
        return true;
    case VK_DOWN:
        if (m_chosen / m_columns == last / m_columns) return false;
        m_chosen = std::min(m_chosen + m_columns, last);
        return true;
    case VK_HOME: m_chosen = 0; return true;
    case VK_END: m_chosen = last; return true;
    default: return false;
    }
}

spoken result_tiles::told(int, int row) const {
    const int count = static_cast<int>(m_all.size());
    if (row < 0) return {.is = spoken::role::list, .name = m_round ? L"Artists" : L"Albums", .at = area(), .rows = count, .row = static_cast<int>(m_chosen)};
    const auto index = static_cast<size_t>(row);
    return {.is = spoken::role::row, .id = m_all[index].id, .name = joined({m_all[index].name, m_best && row == 0 ? opens_with_enter : L"", m_all[index].line}),
        .at = place_of(index), .chosen = index == m_chosen, .place = row + 1, .of = count};
}

void result_tiles::use(int, int row) {
    if (row >= 0) m_do.open(static_cast<size_t>(row));
}

void draw_best(painter& p, const paints& c, const rect& r, bool pointed) {
    constexpr wchar_t sign_return = 0xE751;
    p.box(r, corner, pointed ? c.plate_on : c.plate);
    p.icon(sign_return, {r.right - result_side - return_sign / 2, centre(r).y}, return_sign, c.ink_secondary);
}

void result_tiles::draw(painter& p, const paints& c) {
    const rect sight = p.in_sight();
    const float down = result_high + result_row_gap;
    const auto above = static_cast<size_t>(std::max(0.f, (sight.top - area().top) / down));
    for (size_t i = above * m_columns; i < m_all.size() && place_of(i).top < sight.bottom; ++i) {
        const auto& one = m_all[i];
        const rect r = place_of(i);
        const bool pointed = m_pointed == static_cast<int>(i), best = m_best && i == 0;
        if (best) draw_best(p, c, r, pointed);
        else if (pointed) p.box(r, corner, c.plate);
        const rect picture = at(r.left + result_side, centre(r).y - result_picture / 2, result_picture, result_picture);
        m_round ? draw_round(p, c, picture, m_tools.covers, one.picture) : draw_picture(p, c, picture, m_tools.covers, one.picture);
        const float left = picture.right + result_side, right = r.right - result_side - (best ? return_sign + result_side : 0), middle = centre(r).y;
        p.text(type::strong, one.name, {left, middle - 19, right, middle}, c.ink);
        p.text(type::minor, one.line, {left, middle, right, middle + 17}, c.ink_secondary);
        if (stop() == 0 && m_chosen == i) p.edge(r, corner, focus_line, c.ink);
    }
}

} // namespace segno
