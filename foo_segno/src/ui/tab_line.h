#pragma once

#include "ui/buttons.h"

#include <functional>

namespace segno {

// Words in a row at a page's top, one of which is chosen: the orders of the albums, the kinds of results.
class tab_line : public buttons {
public:
    tab_line(const painter& p, std::vector<const wchar_t*> words, std::function<void(int)> choose);
    void mark(int index) { m_marked = index; }
    int marked() const { return m_marked; }
    void lay(float left, float top); // the first word begins at `left`

    void draw(painter& p, const paints& c) override;
    spoken told(int stop, int = -1) const override { return told_tab(stop, stop == m_marked, stop + 1, stops()); }

private:
    void pressed(int index) override { m_choose(index); }
    std::wstring name_of(int index) const override { return m_words[static_cast<size_t>(index)]; }
    const std::vector<const wchar_t*> m_words;
    const std::function<void(int)> m_choose;
    std::vector<float> m_wide;
    int m_marked = 0;
};

} // namespace segno
