#include "ui/details.h"

#include "look/measures.h"
#include "ui/facts.h"

#include <cmath>

namespace segno {

using namespace measure;

std::wstring genres_in_line(const std::vector<std::wstring>& genres) {
    std::wstring line;
    for (const auto& one : genres) line += (line.empty() ? L"" : L", ") + one;
    return line;
}

std::wstring plays_line(int count, int64_t last) {
    return count ? joined({number_of(count), last ? L"last " + gone_by(last, std::time(nullptr)) : L""}) : L"";
}

void details::show(std::vector<fact> facts, const std::vector<std::wstring>& genres) {
    m_facts = std::move(facts);
    std::erase_if(m_facts, [](const fact& f) { return f.value.empty(); });
    m_genres = genres_in_line({genres.begin(), genres.begin() + std::min<ptrdiff_t>(3, std::ssize(genres))});
}

float details::lay(float left, float top, float wide) {
    if (m_facts.empty()) {
        place({left, top, left, top});
        return 0;
    }
    m_buttons[0].at = at(left - 8, top, wide + 16, details_line);
    const float below = m_tools.memory.details_folded ? (m_genres.empty() ? 0 : details_row) : 8 + static_cast<float>(m_facts.size()) * (details_row + details_row_gap);
    place(at(left - 8, top, wide + 16, details_line + below));
    return details_line + below;
}

void details::draw(painter& p, const paints& c) {
    if (m_facts.empty()) return;
    constexpr wchar_t open = 0xE70E, closed = 0xE70D;
    const bool is_folded = m_tools.memory.details_folded;
    const rect& r = m_buttons[0].at;
    draw_plate(p, c, 0, false);
    const float left = r.left + 8, right = r.right - 8;
    p.text(type::strong, L"Details", {left, r.top, right, r.bottom}, c.ink);
    p.icon(is_folded ? closed : open, {right - 9, centre(r).y}, 10, c.ink_secondary);
    if (is_folded) return p.text(type::minor, m_genres, {left, r.bottom, right, r.bottom + details_row}, c.ink_secondary);
    float label = right - left < details_narrow ? details_label_narrow : details_label;
    for (const fact& one : m_facts) label = std::max(label, std::ceil(p.text_width(type::facts, one.label)) + details_label_gap);
    const float values = left + label;
    float y = r.bottom + 8;
    for (const fact& one : m_facts) {
        p.text(type::facts, one.label, {left, y, values, y + details_row}, c.ink_faint);
        if (one.sign) p.icon(one.sign, {values + details_sign / 2, y + details_row / 2}, details_sign, c.ink);
        p.text(type::facts, one.value, {values + (one.sign ? details_sign + 6 : 0), y, right, y + details_row}, c.ink);
        y += details_row + details_row_gap;
    }
}

// Open, it says all the facts: they are no stops of their own.
spoken details::told(int stop, int row) const {
    spoken made = buttons::told(stop, row);
    made.is = spoken::role::fold;
    made.chosen = !m_tools.memory.details_folded;
    if (*made.chosen)
        for (const fact& one : m_facts) made.name = joined({made.name, one.label + (L" " + one.value)});
    return made;
}

void details::pressed(int) {
    auto memory = m_tools.memory;
    memory.details_folded = !memory.details_folded;
    m_tools.remember(memory);
    folded();
}

} // namespace segno
