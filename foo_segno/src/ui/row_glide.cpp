#include "ui/row_glide.h"

#include <utility>

namespace segno {

void row_glide::change(const std::vector<size_t>& was, const std::vector<float>& tops, const std::vector<float>& tops_before) {
    const auto before = std::exchange(m_rows, std::vector<row>(was.size()));
    const size_t count = tops_before.empty() ? 0 : tops_before.size() - 1;
    std::vector<bool> stays(count);
    for (size_t i = 0; i < was.size(); ++i) {
        row& one = m_rows[i];
        if (was[i] == none) {
            one.seen.x = 0;
            continue;
        }
        stays[was[i]] = true;
        if (!before.empty()) one = before[was[i]]; // it goes on from where it is
        one.aside.x += tops_before[was[i]] - tops[i];
    }
    m_gone.clear();
    for (size_t i = 0; i < count; ++i)
        if (!stays[i]) {
            gone one{i, tops_before[i] + (before.empty() ? 0 : before[i].aside.x)};
            if (!before.empty()) one.seen.x = before[i].seen.x;
            one.seen.to = 0;
            m_gone.push_back(one);
        }
}

float row_glide::step(passed t) {
    bool moving = false;
    for (row& one : m_rows) {
        moving |= one.aside.step(t);
        moving |= one.seen.step(t);
    }
    if (!moving) m_rows.clear();
    std::erase_if(m_gone, [t](gone& one) { return !one.seen.step(t); });
    return next_step(moves());
}

} // namespace segno
