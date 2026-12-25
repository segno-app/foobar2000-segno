#pragma once

#include "draw/painter.h"

#include <cstdint>
#include <span>
#include <string>
#include <unordered_map>

namespace segno {

// The cover pictures of all pages, on the graphics device. Those not used for longest go when they get too many, all of them when
// the device is another one: then find() gives nothing, and the page asks for the picture again.
//
// UI thread only; belongs to the frame.
class cover_cache {
public:
    static constexpr size_t usual_limit = size_t{128} << 20; // bytes: three times what a page full of covers takes at 200 %
    explicit cover_cache(size_t limit = usual_limit) : m_limit(limit) {}

    // The key names cover and size. What comes back is for the drawing of this moment: never keep it. Null: it is not there.
    ID2D1Bitmap1* find(const painter& p, const std::string& key);
    // pixels as for upload_cover(). They are not kept while there is no device: the next find() says so.
    void add(painter& p, const std::string& key, std::span<const uint32_t> pixels);

private:
    struct entry {
        ComPtr<ID2D1Bitmap1> bits;
        size_t bytes = 0;
        uint64_t used = 0;
    };
    void check_device(const painter& p);
    void remove(std::unordered_map<std::string, entry>::iterator at);

    const size_t m_limit;
    std::unordered_map<std::string, entry> m_entries;
    size_t m_bytes = 0;
    uint64_t m_uses = 0;
    unsigned m_device = 0;
};

} // namespace segno
