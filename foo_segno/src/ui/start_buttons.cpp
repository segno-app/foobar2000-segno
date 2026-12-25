#include "ui/start_buttons.h"

#include "look/measures.h"

#include <cmath>

namespace segno {

using namespace measure;

// Play, Pause and Resume are what every page can come to say.
void start_buttons::show(std::wstring now, bool on, bool with_more, int song) {
    m_word = std::move(now);
    m_widest = std::max({word(m_word), word(L"Play"), word(L"Pause"), word(L"Resume"), song ? word(L"Resume song " + std::to_wstring(song)) : 0.f});
    m_with_more = with_more;
    m_buttons[play].on = m_buttons[ways].on = m_buttons[shuffle].on = on;
    m_buttons[more].on = with_more;
}

float start_buttons::word(const std::wstring& of) const { return std::ceil(m_tools.paint.text_width(type::strong, of)); }

static float play_wide(float word) { return word_button_side + 14 + word_button_gap + word + word_button_end; }

float start_buttons::row(float word_wide, bool shuffle_word) const {
    const float shuffle_wide = shuffle_word ? pill_side + sign + word_button_gap + std::ceil(m_tools.paint.text_width(type::body, L"Shuffle")) + pill_end : pill_alone;
    return play_wide(word_wide) + ways_button + pill_gap + shuffle_wide + (m_with_more ? pill_gap + button : 0);
}

void start_buttons::lay(float left, float top, float most) {
    m_shuffle_word = row(m_widest, true) <= most;
    m_shown = row(m_widest, false) <= most ? m_word : m_word.substr(0, m_word.find(L' ')); // Resume song 12
    const float play_now = play_wide(word(m_shown)), wide = row(word(m_shown), m_shuffle_word), end = left + wide - (m_with_more ? pill_gap + button : 0);
    m_buttons[play].at = at(left, top, play_now, button);
    m_buttons[ways].at = at(left + play_now, top, ways_button, button);
    m_buttons[shuffle].at = {m_buttons[ways].at.right + pill_gap, top, end, top + button};
    m_buttons[more].at = m_with_more ? at(end + pill_gap, top, button, button) : rect{};
    place(at(left, top, wide, button));
}
void start_buttons::draw(painter& p, const paints& c) {
    constexpr wchar_t sign_play = 0xF5B0, sign_pause = 0xF8AE, sign_down = 0xE70D, sign_shuffle = 0xE8B1, sign_more = 0xE712;
    const rect &a = m_buttons[play].at, &w = m_buttons[ways].at, &s = m_buttons[shuffle].at;
    const bool on = m_buttons[play].on;
    const colour& ink = on ? c.on_round : c.ink_off;
    p.box({a.left, a.top, w.right, a.bottom}, button / 2, on ? c.round : c.pill);
    // Each half has its own light: what is outside of it is cut off, so that both have the pill's corners.
    for (const int half : {play, ways}) {
        p.cut(m_buttons[half].at);
        draw_pointed(p, half, {a.left, a.top, w.right, a.bottom}, button / 2, c.round_pointed);
        p.uncut();
    }
    if (on) p.box(at(w.left, w.top, 1, height(w)), 0, c.on_round_line);
    if (stop() == play || stop() == ways) {
        // Round only where the pill ends.
        const rect ring = grown({a.left, a.top, w.right, a.bottom}, 3);
        p.cut(stop() == play ? rect{ring.left, ring.top, a.right + 1, ring.bottom} : rect{w.left, ring.top, ring.right, ring.bottom});
        p.edge(ring, button / 2 + 3, focus_line, c.ink);
        p.uncut();
        p.box(at(w.left, ring.top, 1, height(ring)), 0, c.ink);
    }
    p.icon(m_word == L"Pause" ? sign_pause : sign_play, {a.left + word_button_side + 7, centre(a).y}, 14, ink);
    p.text(type::strong, m_shown, {a.left + word_button_side + 14 + word_button_gap, a.top, a.right, a.bottom}, ink);
    p.icon(sign_down, {centre(w).x - 1, centre(w).y}, 10, ink);

    p.box(s, button / 2, c.pill);
    draw_pointed(p, shuffle, s, button / 2, c.pill_pointed);
    if (stop() == shuffle) p.edge(s, button / 2, focus_line, c.ink);
    const colour& quiet = on ? c.ink_button : c.ink_off;
    p.icon(sign_shuffle, {m_shuffle_word ? s.left + pill_side + sign / 2 : centre(s).x, centre(s).y}, sign, quiet);
    if (m_shuffle_word) p.text(type::body, L"Shuffle", {s.left + pill_side + sign + word_button_gap, s.top, s.right, s.bottom}, quiet);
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
