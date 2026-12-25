#include "ui/news.h"

#include "look/measures.h"

#include <cmath>

namespace segno {

using namespace measure;

constexpr const wchar_t* try_again = L"Try Again";

news::news(const page_tools& t) : buttons(1), m_tools(t), m_button_width(std::ceil(t.paint.text_width(type::strong, try_again)) + 2 * flat_button_side) { show(); }

void news::changed(change c) {
    if (c == change::notice) {
        m_notice = m_tools.segno.notice();
        m_leaves = m_notice.empty() ? never : news_rest;
    }
    if (c == change::notice || c == change::connection) show();
}

void news::show() {
    const auto now = m_tools.segno.connection();
    m_can_try = false;
    if (!m_notice.empty()) m_words = m_notice;
    else if (now == connection::no_answer || now == connection::server_error) {
        m_words = now == connection::no_answer ? L"Segno does not answer." : L"Segno has a problem.";
        m_can_try = true;
    } else m_words = now == connection::reconnecting ? L"Reconnecting…" : L"";
    lay(m_at.x, m_at.y);
}

void news::lay(float middle, float foot) {
    m_at = {middle, foot};
    if (m_words.empty()) return place({});
    const float words = std::ceil(m_tools.paint.text_width(type::body, m_words)), wide = news_side + words + (m_can_try ? 8 + m_button_width + 4 : news_side);
    place(at(std::round(middle - wide / 2), foot - news_line, wide, news_line));
    const rect& r = area();
    m_buttons[0].on = m_can_try;
    m_buttons[0].at = {r.right - 4 - m_button_width, r.top + 4, r.right - 4, r.bottom - 4};
}

float news::step(passed t) {
    if (m_leaves < never && (m_leaves -= t.seconds) <= 0) {
        m_leaves = never;
        m_notice.clear();
        show();
        return 0;
    }
    return std::min(m_leaves, buttons::step(t));
}

void news::draw(painter& p, const paints& c) {
    if (m_words.empty()) return;
    const rect& r = area();
    p.box(r, corner, c.ground);
    p.box(r, corner, c.plate_on);
    p.edge(r, corner, p.hairline(), c.cover_edge);
    p.text(type::body, m_words, {r.left + news_side, r.top, r.right, r.bottom}, c.ink);
    if (!m_can_try) return;
    draw_plate(p, c, 0, false);
    p.text(type::strong, try_again, m_buttons[0].at, c.accent_text, side::middle);
}

} // namespace segno
