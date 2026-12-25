#include "ui/start_buttons.h"

#include "look/measures.h"

#include <cmath>

namespace segno {

using namespace measure;

void start_buttons::show(std::wstring word, bool on, bool with_more) {
    m_word = std::move(word);
    m_with_more = with_more;
    m_buttons[play].on = m_buttons[ways].on = m_buttons[shuffle].on = on;
    m_buttons[more].on = with_more;
}

void start_buttons::lay(float left, float top, float most) {
    const auto play_wide = [&] { return word_button_side + 14 + word_button_gap + std::ceil(m_tools.paint.text_width(type::strong, m_shown)) + word_button_end; };
    const float word = std::ceil(m_tools.paint.text_width(type::body, L"Shuffle"));
    const auto shuffle_wide = [&] { return m_shuffle_word ? 2 * flat_button_side + sign + word_button_gap + word : button; };
    const auto wide = [&] { return play_wide() + ways_button + flat_button_gap + shuffle_wide() + (m_with_more ? flat_button_gap + button : 0); };
    m_shown = m_word;
    m_shuffle_word = true;
    if (wide() > most) m_shown = m_word.substr(0, m_word.find(L' ')); // Resume song 12
    if (wide() > most) m_shuffle_word = false;
    m_buttons[play].at = at(left, top, play_wide(), button);
    m_buttons[ways].at = at(m_buttons[play].at.right, top, ways_button, button);
    m_buttons[shuffle].at = at(m_buttons[ways].at.right + flat_button_gap, top, shuffle_wide(), button);
    m_buttons[more].at = m_with_more ? at(m_buttons[shuffle].at.right + flat_button_gap, top, button, button) : rect{};
    place(at(left, top, wide(), button));
}

void start_buttons::draw(painter& p, const paints& c) {
    constexpr wchar_t sign_play = 0xF5B0, sign_pause = 0xF8AE, sign_down = 0xE70D, sign_shuffle = 0xE8B1, sign_more = 0xE712;
    const rect &a = m_buttons[play].at, &w = m_buttons[ways].at, &s = m_buttons[shuffle].at;
    const bool on = m_buttons[play].on;
    const colour& ink = on ? c.on_accent : c.ink_off;
    p.box({a.left, a.top, w.right, a.bottom}, corner, on ? c.accent : c.plate);
    // Each half has its own light: what is outside of it is cut off, so that both have the pill's corners.
    for (const int half : {play, ways}) {
        p.cut(m_buttons[half].at);
        draw_pointed(p, half, {a.left, a.top, w.right, a.bottom}, corner, c.plate_on);
        p.uncut();
    }
    {
        const painter::moved faint(p, 0.4f, 0, 0);
        p.box(at(w.left, w.top, 1, height(w)), 0, c.ground);
    }
    for (const int half : {play, ways})
        if (stop() == half) p.edge(grown(m_buttons[half].at, 3), corner + 3, focus_line, c.ink);
    p.icon(m_word == L"Pause" ? sign_pause : sign_play, {a.left + word_button_side + 7, centre(a).y}, 14, ink);
    p.text(type::strong, m_shown, {a.left + word_button_side + 14 + word_button_gap, a.top, a.right, a.bottom}, ink);
    p.icon(sign_down, centre(w), 10, ink);

    draw_plate(p, c, shuffle, false);
    const colour& quiet = on ? c.ink_button : c.ink_off;
    p.icon(sign_shuffle, {m_shuffle_word ? s.left + flat_button_side + sign / 2 : centre(s).x, centre(s).y}, sign, quiet);
    if (m_shuffle_word) p.text(type::body, L"Shuffle", {s.left + flat_button_side + sign + word_button_gap, s.top, s.right, s.bottom}, quiet);
    if (!m_with_more) return;
    draw_plate(p, c, more, false);
    p.icon(sign_more, centre(m_buttons[more].at), sign, c.ink_button);
}

std::wstring start_buttons::name_of(int index) const {
    return index == play ? m_word : index == ways ? L"More ways to play" : index == shuffle ? L"Shuffle" : words_of(index);
}

void start_buttons::pressed(int index) {
    switch (index) {
    case play: return m_do.play();
    case ways: return m_do.ways(m_buttons[ways].at);
    case shuffle: return m_do.shuffle();
    default: return m_do.more(m_buttons[more].at);
    }
}

} // namespace segno
