#include "draw/cover_cache.h"

#include "draw/cover.h"

#include <algorithm>

namespace segno {

void cover_cache::check_device(const painter& p) {
    if (m_device == p.device()) return;
    m_entries.clear();
    m_bytes = 0;
    m_device = p.device();
}

ID2D1Bitmap1* cover_cache::find(const painter& p, const std::string& key) {
    check_device(p);
    const auto at = m_entries.find(key);
    if (at == m_entries.end()) return nullptr;
    at->second.used = ++m_uses;
    return at->second.bits.Get();
}

void cover_cache::remove(std::unordered_map<std::string, entry>::iterator at) {
    m_bytes -= at->second.bytes;
    m_entries.erase(at);
}

void cover_cache::add(painter& p, const std::string& key, std::span<const uint32_t> pixels) {
    check_device(p);
    auto bits = p.dc() ? upload_cover(p, pixels) : nullptr;
    if (!bits) return;
    if (const auto old = m_entries.find(key); old != m_entries.end()) remove(old);
    m_entries.emplace(key, entry{std::move(bits), pixels.size_bytes(), ++m_uses});
    m_bytes += pixels.size_bytes();
    // The newest stays, even if it is larger than the limit all by itself.
    while (m_bytes > m_limit && m_entries.size() > 1)
        remove(std::ranges::min_element(m_entries, {}, [](const auto& e) { return e.second.used; }));
}

} // namespace segno
