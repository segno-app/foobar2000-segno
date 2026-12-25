#include "ui/top_bar.h"

#include "look/measures.h"
#include "ui/frame_layout.h"

namespace segno {
namespace {
constexpr const wchar_t* names[section_count] = {L"Home", L"Artists", L"Albums"};
constexpr wchar_t sign_arrow = 0xE72B, sign_menu = 0xE700, sign_queue = 0xE90D;
} // namespace

top_bar::top_bar(const painter& p, actions a) : buttons(button_count), m_do(std::move(a)) {
    // As wide as the marked one's letters, so that nothing moves when another gets marked.
    for (const auto* name : names) m_words.push_back(p.text_width(type::strong, name));
}

void top_bar::show(section marked, bool can_go_back, bool queue_open) {
    m_marked = marked;
    m_buttons[back].on = can_go_back;
    m_queue_open = queue_open;
}

void top_bar::place(const rect& area) {
    part::place(area);
    const auto l = lay_out_bar(area, m_words);
    m_buttons[back].at = l.lead;
    for (int i = 0; i < section_count; ++i) m_buttons[first_section + i].at = l.sections[i];
    m_buttons[menu].at = l.tools[static_cast<size_t>(tool::menu)];
    m_buttons[show_queue].at = l.tools[static_cast<size_t>(tool::show_queue)];
}

void top_bar::draw(painter& p, const paints& c) {
    using namespace measure;
    const auto& b = m_buttons[back];
    draw_plate(p, c, back, false);
    p.icon(sign_arrow, centre(b.at), sign_back, b.on ? c.ink_button : c.ink_off);

    for (int i = 0; i < section_count; ++i) draw_tab(p, c, first_section + i, names[i], static_cast<int>(m_marked) == i);

    draw_plate(p, c, menu, false);
    p.icon(sign_menu, centre(m_buttons[menu].at), sign, c.ink_button);
    draw_plate(p, c, show_queue, m_queue_open);
    p.icon(sign_queue, centre(m_buttons[show_queue].at), sign, m_queue_open ? c.ink : c.ink_button);
}

std::wstring top_bar::words_of(int index) const {
    return index == back ? L"Back (Alt+Left)" : index == menu ? L"Menu" : index == show_queue ? L"Queue (Ctrl+Alt+Q)" : L"";
}

void top_bar::pressed(int index) {
    if (index == back) m_do.back();
    else if (index == menu) m_do.menu();
    else if (index == show_queue) m_do.toggle_queue();
    else m_do.open(static_cast<section>(index - first_section));
}

} // namespace segno
