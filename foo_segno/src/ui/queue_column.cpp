#include "ui/queue_column.h"

#include "look/measures.h"
#include "ui/playing.h"
#include "ui/queue_lines.h"

#include <cmath>
#include <utility>

namespace segno {

using namespace measure;

queue_column::queue_column(const page_tools& t)
    : m_tools(t), m_list(t, {queue_row, type::body, type::body, type::minor, 32, 44}) {
    consist_of({&m_list});
    changed(change::live);
}

void queue_column::changed(change c) {
    if (c != change::live) return;
    const auto& l = m_tools.segno.live();
    m_list.show(queue_lines(l), l.current < 0 ? std::nullopt : std::optional(static_cast<size_t>(l.current)), playing_sign(l), std::exchange(m_queue, l.queue_id) != l.queue_id);
}

void queue_column::place(const rect& r) {
    part::place(r);
    m_list.place({r.left + queue_side - plate_out, r.top + queue_top + queue_title_line, r.right - queue_side + plate_out, r.bottom});
}

void queue_column::carry(std::optional<point> at, const dragged& what) {
    m_adds = at && what.rows.empty() && m_tools.segno.live().entries.empty();
    m_list.carry(at, what);
}

// Nothing starts by that (design guide §3).
void queue_column::drop(const dragged& what) {
    if (!std::exchange(m_adds, false)) return m_list.drop(what);
    std::visit([&s = m_tools.segno](const auto& of) {
        if constexpr (std::is_same_v<std::decay_t<decltype(of)>, service::artist_id>) s.append_artist(of.id);
        else s.append(of);
    }, what.of);
}

void queue_column::draw(painter& p, const paints& c) {
    const rect& r = area();
    // Only the upper left corner is round: the others lie outside what is cut out.
    p.cut(r);
    const rect plate{r.left, r.top, r.right + queue_corner, r.bottom + queue_corner};
    if (m_over) p.ground(plate, queue_corner);
    const float top = r.top + queue_top;
    p.text(type::title, L"Queue", {r.left + queue_side, top, r.right - queue_side, top + queue_title_line}, c.ink);
    if (m_adds) {
        constexpr wchar_t plus = 0xE710;
        const rect drop{r.left + queue_side - plate_out, top + queue_title_line + 12, r.right - queue_side + plate_out, r.bottom - queue_side};
        p.edge(drop, corner, drop_line, c.accent);
        p.icon(plus, {centre(drop).x, centre(drop).y - 20}, 24, c.ink_button);
        p.text(type::body, L"Drop to add", {drop.left, centre(drop).y, drop.right, centre(drop).y + 24}, c.ink, side::middle);
    } else if (m_tools.segno.live().entries.empty())
        p.text(type::body, L"Nothing queued", {r.left + queue_side, top + queue_title_line + 12, r.right - queue_side, top + queue_title_line + 32}, c.ink_secondary);
    composite::draw(p, c);
    // Over all of it, so that the list's ends, which fade into the ground, have the same colour.
    p.box(plate, queue_corner, m_over ? c.pane_over : c.pane);
    p.uncut();
}
float queue_edge::step(passed t) {
    if (!m_pointed || m_rested >= queue_edge_rest) return never;
    m_rested += t.seconds;
    return std::max(0.f, queue_edge_rest - m_rested);
}

void queue_edge::draw(painter& p, const paints& c) {
    const rect& r = area();
    const float x = centre(r).x;
    if (stop() == 0) p.box({x - focus_line / 2, r.top, x + focus_line / 2, r.bottom}, 0, c.ink);
    else if (m_from || (m_pointed && m_rested >= queue_edge_rest)) p.box({x - 0.5f, r.top, x + 0.5f, r.bottom}, 0, c.grip);
}

void queue_edge::hover(std::optional<point> at) {
    const bool pointed = at && inside(area(), *at);
    if (pointed && !m_pointed) m_rested = 0;
    m_pointed = pointed;
}

bool queue_edge::press(point at, mouse_press c) {
    if (c.twice) {
        m_do.reset();
        return false;
    }
    m_from = at.x;
    return true;
}

void queue_edge::drag(point at) {
    if (!m_from || (!m_dragged && std::abs(at.x - *m_from) < queue_edge_slack)) return;
    if (!std::exchange(m_dragged, true)) m_do.begin();
    m_do.move(*m_from - at.x);
}

void queue_edge::release(point at) {
    drag(at);
    cancel();
}

void queue_edge::cancel() {
    m_from = {};
    if (std::exchange(m_dragged, false)) m_do.finish();
}

bool queue_edge::key(const key_press& k) {
    if (!k.plain() || (k.code != VK_LEFT && k.code != VK_RIGHT)) return false;
    m_do.begin();
    m_do.move(k.code == VK_LEFT ? queue_edge_step : -queue_edge_step);
    m_do.finish();
    return true;
}

} // namespace segno
