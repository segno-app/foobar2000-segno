#include "ui/title_page.h"

#include "look/measures.h"

namespace segno {

using namespace measure;

void title_page::place(const rect& area) {
    part::place(area);
    m_scroller.place({area.left + margin, area.top, area.right - margin, area.bottom}, page_top + title_line + page_top);
}

void title_page::draw(painter& p, const paints& c) {
    const rect& r = area();
    const float top = r.top + page_top - m_scroller.y();
    m_scroller.begin(p);
    p.text(type::page_title, m_title, {r.left + margin, top, r.right - margin, top + title_line}, c.ink);
    m_scroller.end(p, c);
}

bool title_page::press(point at, bool) {
    if (!m_scroller.on_bar(at)) return false;
    m_scroller.grab(at);
    return true;
}

void title_page::wheel(float notches) { m_scroller.by(-notches * scroll_notch); }

bool title_page::key(const key_press& k) {
    if (!k.plain() || m_scroller.most() <= 0) return false;
    switch (k.code) {
    case VK_UP: m_scroller.by(-scroll_notch / 2); return true;
    case VK_DOWN: m_scroller.by(scroll_notch / 2); return true;
    case VK_PRIOR: m_scroller.by(-m_scroller.page()); return true;
    case VK_NEXT: m_scroller.by(m_scroller.page()); return true;
    case VK_HOME: m_scroller.go(0); return true;
    case VK_END: m_scroller.go(m_scroller.most()); return true;
    default: return false;
    }
}

} // namespace segno
