#include "ui/details.h"

#include "look/measures.h"
#include "ui/facts.h"
#include "ui/playing.h"

#include <algorithm>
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

details::fact stopped_fact(const album::resume_at& at, const live& l, std::time_t now) {
    details::fact f{L"Stopped"};
    std::wstring device;
    if (at.by) {
        f.sign = device_sign(*at.by);
        device = std::ranges::any_of(l.devices, [&](const live::device& d) { return d.here && d.id == at.device_id; }) ? L"This PC" : at.device;
    }
    if (!at.when) return f.value = std::move(device), f;
    f.value = gone_by(at.when, now, true);
    if (f.value == L"now") f.value = L"just now"; // "Now" alone would say that it plays
    f.value[0] = static_cast<wchar_t>(towupper(f.value[0]));
    f.whose = std::move(device);
    return f;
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
    float label = wide < details_narrow ? details_label_narrow : details_label;
    for (const fact& one : m_facts) label = std::max(label, std::ceil(m_tools.paint.text_width(type::facts, one.label)) + details_label_gap);
    m_values = left + label;
    const float below = m_tools.memory.details_folded ? (m_genres.empty() ? 0 : details_row) : 8 + static_cast<float>(m_facts.size()) * (details_row + details_row_gap);
    place(at(left - 8, top, wide + 16, details_line + below));
    return details_line + below;
}

rect details::row(size_t i) const {
    const rect& r = m_buttons[0].at;
    return at(r.left + 8, r.bottom + 8 + static_cast<float>(i) * (details_row + details_row_gap), width(r) - 16, details_row);
}

rect details::sign_place(size_t i) const { return at(m_values, centre(row(i)).y - details_sign / 2, details_sign, details_sign); }

hint details::tip() const {
    if (m_pointed && !m_tools.memory.details_folded)
        for (size_t i = 0; i < m_facts.size(); ++i)
            if (!m_facts[i].whose.empty() && inside(sign_place(i), *m_pointed)) return {m_facts[i].whose, sign_place(i)};
    return {};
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
    for (size_t i = 0; i < m_facts.size(); ++i) {
        const fact& one = m_facts[i];
        const rect line = row(i);
        p.text(type::facts, one.label, {line.left, line.top, m_values, line.bottom}, c.ink_faint);
        if (one.sign) p.icon(one.sign, centre(sign_place(i)), details_sign, c.ink_secondary);
        p.text(type::facts, one.value, {m_values + (one.sign ? details_sign + 6 : 0), line.top, line.right, line.bottom}, c.ink);
    }
}

// Open, it says all the facts: they are no stops of their own.
spoken details::told(int stop, int row) const {
    spoken made = buttons::told(stop, row);
    made.is = spoken::role::fold;
    made.chosen = !m_tools.memory.details_folded;
    if (*made.chosen)
        for (const fact& one : m_facts) made.name = joined({made.name, one.label + (L", " + one.value) + (one.whose.empty() ? L"" : L", " + one.whose)});
    return made;
}

void details::pressed(int) {
    auto memory = m_tools.memory;
    memory.details_folded = !memory.details_folded;
    m_tools.remember(memory);
    folded();
}

} // namespace segno
