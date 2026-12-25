#include "draw/headline.h"

#include <cmath>

namespace segno {

float headline::line(float size) { return std::round(size * 1.34f); }

void headline::fit(const painter& p, std::wstring words, float wide, const sizes& in) {
    if (m_layout && words == m_words && wide == m_wide && in.most == m_in.most && in.least == m_in.least && in.two == m_in.two) return;
    m_words = std::move(words), m_wide = wide, m_in = in;
    const auto fits = [&](float size) {
        DWRITE_TEXT_METRICS m{};
        if (const auto free = p.title(m_words, size, 1e6f, line(size), 1)) free->GetMetrics(&m);
        return m.widthIncludingTrailingWhitespace <= wide;
    };
    m_size = in.most;
    while (m_size > in.least && !fits(m_size)) m_size -= 2;
    m_lines = 1;
    if (in.two > 0 && !fits(m_size)) m_size = in.two, m_lines = 2;
    m_layout = p.title(m_words, m_size, wide, line(m_size), m_lines);
}

float headline::rise() const { return (line(m_size) - 0.7f * m_size) / 2 - 1; }

void headline::draw(painter& p, point to, const colour& c) const {
    // The first letter's own margin is taken off, so that it begins where the lines below begin.
    p.text(m_layout.Get(), m_words, {to.x - 0.045f * m_size, to.y, to.x + m_wide, to.y + high()}, c);
}

} // namespace segno
