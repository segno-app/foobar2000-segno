#pragma once

#include "draw/spring.h"

#include <cstddef>
#include <vector>

namespace segno {

// How the rows of a list stand while it changes: one that stays glides to its new place, a new one fades in, and one that is gone fades
// out where it stood (FB-UI-07). It knows only places. What can be clicked is at its new place at once.
//
// UI thread only; a member of the list.
class row_glide {
public:
    static constexpr size_t none = static_cast<size_t>(-1);
    // The list has changed. was: for each row its index before, or none. The tops are from the top of the list.
    void change(const std::vector<size_t>& was, const std::vector<float>& tops, const std::vector<float>& tops_before);
    void finish() { m_rows.clear(), m_gone.clear(); }
    float step(passed t);

    bool moves() const { return !m_rows.empty() || !m_gone.empty(); }
    float aside(size_t row) const { return m_rows.empty() ? 0 : m_rows[row].aside.x; } // how far below its place it stands
    float strength(size_t row) const { return m_rows.empty() ? 1 : m_rows[row].seen.x; }

    struct gone {
        size_t row; // its index before the change
        float top;
        spring seen{1, 26};
    };
    const std::vector<gone>& left() const { return m_gone; } // of the last change

private:
    struct row {
        spring aside{0, 16, 0.1f}, seen{1, 13};
    };
    std::vector<row> m_rows; // none while all of them stand
    std::vector<gone> m_gone;
};

} // namespace segno
