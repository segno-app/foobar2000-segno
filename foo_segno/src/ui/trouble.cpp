#include "ui/trouble.h"

#include "look/measures.h"

#include <cmath>

namespace segno {

using namespace measure;

constexpr const wchar_t* try_again = L"Try Again";

trouble::trouble(const page_tools& t, std::function<void()> again)
    : buttons(1), m_again(std::move(again)), m_button_width(std::ceil(t.paint.text_width(type::strong, try_again)) + 2 * word_button_side) {}

std::wstring trouble::name_of(int) const { return try_again; }

void trouble::failed(bool gone, std::wstring_view what) {
    m_words = gone ? L"This is no longer in the library." : L"Segno could not load " + std::wstring(what) + L".";
    m_buttons[0].on = m_can_try = !gone;
}

void trouble::say(std::wstring words) {
    m_words = std::move(words);
    m_buttons[0].on = m_can_try = false;
}

void trouble::lay(float left, float top, float wide) {
    place(at(left, top, wide, 20 + page_top + button));
    m_buttons[0].at = at(left, top + 20 + page_top, m_button_width, button);
}

void trouble::draw(painter& p, const paints& c) {
    const rect& r = area();
    p.text(type::body, m_words, {r.left, r.top, r.right, r.top + 20}, c.ink_secondary);
    if (!m_can_try) return;
    p.box(m_buttons[0].at, corner, c.plate);
    draw_plate(p, c, 0, false);
    p.text(type::strong, try_again, m_buttons[0].at, c.ink, side::middle);
}

} // namespace segno
