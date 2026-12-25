#pragma once

#include "draw/painter.h"

namespace segno {

// A large title that gets smaller until its line has room for it, in steps of 2. One that is still too long stands on two lines of a third
// size, or stays on the one, and ends in dots.
//
// UI thread only; belongs to the page whose title it is. It holds nothing of a graphics device.
class headline {
public:
    struct sizes {
        float most, least;
        float two = 0; // on two lines; 0: always on one
    };
    void fit(const painter& p, std::wstring words, float wide, const sizes& in);

    const std::wstring& words() const { return m_words; }
    float size() const { return m_size; }
    int lines() const { return m_lines; }
    static float line(float size); // how high one is
    float high() const { return line(m_size) * static_cast<float>(m_lines); }
    float rise() const; // how far it stands above a cover, for its letters to begin where the cover does
    void draw(painter& p, point at, const colour& c) const;

private:
    std::wstring m_words;
    float m_wide = 0, m_size = 0;
    sizes m_in{};
    int m_lines = 1;
    ComPtr<IDWriteTextLayout> m_layout;
};

} // namespace segno
