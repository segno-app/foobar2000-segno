#include "ui/tab_line.h"

#include "look/measures.h"

#include <cmath>

namespace segno {

using namespace measure;

tab_line::tab_line(const painter& p, std::vector<const wchar_t*> words, std::function<void(int)> choose)
    : buttons(words.size()), m_words(std::move(words)), m_choose(std::move(choose)) {
    for (const auto* word : m_words) m_wide.push_back(std::ceil(p.text_width(type::strong, word)));
}

void tab_line::lay(float left, float top) {
    float x = left -= section_side;
    for (size_t i = 0; i < m_words.size(); ++i) {
        m_buttons[i].at = at(x, top, m_wide[i] + 2 * section_side, button);
        x += width(m_buttons[i].at);
    }
    place({left, top, x, top + button});
}

void tab_line::draw(painter& p, const paints& c) {
    for (int i = 0; i < stops(); ++i) draw_tab(p, c, i, m_words[static_cast<size_t>(i)], i == m_marked);
}

} // namespace segno
