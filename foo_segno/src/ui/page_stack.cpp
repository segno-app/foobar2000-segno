#include "ui/page_stack.h"

namespace segno {

void page_stack::add(std::unique_ptr<page> p, section from, bool own) {
    if (!m_entries.empty()) m_entries.erase(m_entries.begin() + static_cast<ptrdiff_t>(m_at) + 1, m_entries.end());
    m_entries.push_back({std::move(p), from, own});
    if (m_entries.size() > most + 1) m_entries.erase(m_entries.begin());
    m_at = m_entries.size() - 1;
}

bool page_stack::can_go(int by) const { return by < 0 ? m_at > 0 : m_at + 1 < m_entries.size(); }

void page_stack::go(int by) {
    if (can_go(by)) m_at = by < 0 ? m_at - 1 : m_at + 1;
}

} // namespace segno
