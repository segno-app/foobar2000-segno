#include "ui/post_box.h"

#include <utility>

namespace segno {

void post_box::post(std::weak_ptr<const void> to, std::function<void()> what) {
    const std::lock_guard lock(m_lock);
    if (!m_ring) return;
    m_letters.push_back({std::move(to), std::move(what)});
    m_ring(); // inside the lock: after close() nobody rings at a window that is gone
}

void post_box::deliver() {
    while (true) {
        letter next;
        {
            const std::lock_guard lock(m_lock);
            if (m_letters.empty()) return;
            next = std::move(m_letters.front());
            m_letters.pop_front();
        }
        // One that throws leaves the others for the rings that belong to them.
        if (const auto held = next.to.lock()) next.what();
    }
}

void post_box::close() {
    std::deque<letter> dropped; // goes after the lock, because what is in it may post again
    const std::lock_guard lock(m_lock);
    m_ring = nullptr;
    dropped.swap(m_letters);
}

} // namespace segno
