#include "ui/top_bar.h"

#include "look/measures.h"
#include "ui/frame_layout.h"

namespace segno {
namespace {
constexpr const wchar_t* names[section_count] = {L"Home", L"Artists", L"Albums"};
} // namespace

top_bar::top_bar(const painter& p, actions a) : buttons(button_count), m_do(std::move(a)) {
    // As wide as the marked one's letters, so that nothing moves when another gets marked.
    for (const auto* name : names) m_words.push_back(p.text_width(type::strong, name));
}

void top_bar::show(section marked, bool can_go_back) {
    m_marked = marked;
    m_buttons[back].on = can_go_back;
}

rect top_bar::lay(const rect& all, float dj_words) {
    const auto l = lay_out_bar(all, m_words, dj_words);
    m_buttons[back].at = l.lead;
    for (int i = 0; i < section_count; ++i) m_buttons[first_section + i].at = l.sections[i];
    place({all.left, all.top, l.sections.back().right, all.bottom});
    return l.search;
}

void top_bar::draw(painter& p, const paints& c) {
    constexpr wchar_t sign_arrow = 0xE72B;
    draw_plate(p, c, back, false);
    p.icon(sign_arrow, centre(m_buttons[back].at), measure::sign_back, m_buttons[back].on ? c.ink_button : c.ink_off);
    for (int i = 0; i < section_count; ++i) draw_tab(p, c, first_section + i, names[i], static_cast<int>(m_marked) == i);
}

std::wstring top_bar::name_of(int index) const { return index == back ? words_of(back) : names[index - first_section]; }

spoken top_bar::told(int stop, int row) const {
    if (stop == back) return buttons::told(back, row);
    return told_tab(stop, stop - first_section == static_cast<int>(m_marked), stop - first_section + 1, section_count);
}

void top_bar::pressed(int index) { index == back ? m_do.back() : m_do.open(static_cast<section>(index - first_section)); }

} // namespace segno
