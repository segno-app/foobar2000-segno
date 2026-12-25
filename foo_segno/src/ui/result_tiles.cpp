#include "ui/result_tiles.h"

#include "look/measures.h"
#include "ui/facts.h"

#include <utility>

namespace segno {

using namespace measure;

void result_tiles::show(std::vector<result> all, bool best) {
    m_all = std::move(all);
    m_best = best;
    m_chosen = std::min(m_chosen, m_all.empty() ? 0 : m_all.size() - 1);
    if (m_hover.pointed().index >= static_cast<int>(m_all.size())) m_hover.hover({});
    m_pressed = {};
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

rect result_tiles::cover_place(size_t i) const {
    const rect r = place_of(i);
    return at(r.left + result_side, centre(r).y - result_picture / 2, result_picture, result_picture);
}

cover_hover::target result_tiles::find(point at) const {
    if (!inside(area(), at)) return {};
    const auto column = static_cast<size_t>((at.x - area().left) / (m_wide + result_gap)), row = static_cast<size_t>((at.y - area().top) / (result_high + result_row_gap));
    const size_t i = row * m_columns + column;
    if (column >= m_columns || i >= m_all.size() || !inside(place_of(i), at)) return {};
    return m_hover.find(m_tools.segno.live(), m_all[i].cover, static_cast<int>(i), cover_place(i), at);
}

void result_tiles::hover(std::optional<point> at) {
    const auto on = at ? find(*at) : cover_hover::target{};
    m_hover.hover(on);
    m_light.go(on.index < 0 ? std::nullopt : std::optional(place_of(static_cast<size_t>(on.index))), area());
}

hint result_tiles::tip() const {
    if (m_hover.pointed().index < 0) return {};
    const auto index = static_cast<size_t>(m_hover.pointed().index);
    return m_hover.tip(m_tools.segno.live(), m_all[index].cover, cover_place(index));
}

bool result_tiles::press(point at, mouse_press c) {
    m_pressed = find(at);
    if (!m_hover.press(m_pressed, c.twice)) return m_pressed = {}, true;
    m_drag.press(at, m_pressed.index >= 0 && m_do.drag_of ? std::optional(m_do.drag_of(static_cast<size_t>(m_pressed.index))) : std::nullopt);
    return m_pressed.index >= 0;
}

void result_tiles::release(point at) {
    const cover_hover::target down = std::exchange(m_pressed, {});
    if (down.index < 0 || find(at) != down) return;
    m_chosen = static_cast<size_t>(down.index);
    if (down.on_play) m_do.play(m_chosen);
    else m_do.open(m_chosen);
}

menu result_tiles::menu_at(std::optional<point> at) {
    const int of = at ? find(*at).index : m_all.empty() ? -1 : static_cast<int>(m_chosen);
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
    if (row < 0) return {.is = spoken::role::list, .name = m_name, .at = area(), .rows = count, .row = static_cast<int>(m_chosen)};
    const auto index = static_cast<size_t>(row);
    return {.is = spoken::role::row, .id = m_all[index].id, .name = joined({m_all[index].name, m_best && row == 0 ? opens_with_enter : L"", m_all[index].line, words_of_marks(m_tools.segno.live(), m_all[index].cover)}),
        .at = place_of(index), .chosen = index == m_chosen, .place = row + 1, .of = count};
}

void result_tiles::use(int, int row) {
    if (row >= 0) m_do.open(static_cast<size_t>(row));
}

void draw_best(painter& p, const paints& c, const rect& r) {
    constexpr wchar_t sign_return = 0xE751;
    p.box(r, row_corner, c.plate);
    p.icon(sign_return, {r.right - result_side - return_sign / 2, centre(r).y}, return_sign, c.ink_secondary);
}

void result_tiles::draw(painter& p, const paints& c) {
    const rect sight = p.in_sight();
    const float down = result_high + result_row_gap;
    m_light.draw(p, c.row, row_corner, area());
    const auto above = static_cast<size_t>(std::max(0.f, (sight.top - area().top) / down));
    for (size_t i = above * m_columns; i < m_all.size() && place_of(i).top < sight.bottom; ++i) {
        const auto& one = m_all[i];
        const rect r = place_of(i);
        const bool best = m_best && i == 0;
        if (best) draw_best(p, c, row_plate(r));
        const auto& l = m_tools.segno.live();
        const rect picture = cover_place(i);
        m_hover.draw(p, c, picture, m_tools.covers, l, one.cover, static_cast<int>(i));
        const float left = picture.right + result_side, right = r.right - result_side - (best ? return_sign + result_side : 0), middle = centre(r).y;
        // An artist's name stays white (design guide §5).
        draw_name(p, c, l, type::strong, one.name, {left, middle - 19, right, middle}, one.cover.now, one.cover.now && !one.cover.face.round ? c.accent_text : c.ink);
        p.text(type::minor, one.line, {left, middle, right, middle + 17}, c.ink_secondary);
        if (stop() == 0 && m_chosen == i) p.edge(row_plate(r), row_corner, focus_line, c.ink);
    }
}

} // namespace segno
