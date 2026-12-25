#pragma once

#include "ui/page.h"

#include <functional>
#include <vector>

namespace segno {

enum class section { home, artists, albums };
constexpr int section_count = 3;

// The pages that Back and Forward lead through. A page left is kept whole, so it comes back as it was, with its scroll position
// (REQ-BRW-09).
//
// UI thread only; owns its pages. One that Back and Forward can no longer reach is gone at once: keep no pointer to it.
class page_stack {
public:
    static constexpr size_t most = 50; // the way back; older pages are forgotten

    page_stack(std::unique_ptr<page> first, section s) { add(std::move(first), s, true); }

    page& top() const { return *m_entries[m_at].page; }
    section from() const { return m_entries[m_at].from; }           // the section that the page was opened from: the marked one
    bool at_section() const { return m_entries[m_at].own; }         // it is the section's own page

    // What Forward led to is gone.
    void open(std::unique_ptr<page> p, section s) { add(std::move(p), s, true); } // a section's own page
    void open(std::unique_ptr<page> p) { add(std::move(p), from(), false); }      // one opened from the page that is shown
    bool can_go(int by) const;
    void go(int by); // -1 back, 1 forward; nothing happens at the end
    // Takes these out, wherever they are, and gives them away, so that the caller says when they end. In the place of the one that is
    // shown comes the one before. The last one that is left stays.
    std::vector<std::unique_ptr<page>> drop(const std::function<bool(const page&)>& these);

private:
    struct entry {
        std::unique_ptr<segno::page> page;
        section from;
        bool own;
    };
    void add(std::unique_ptr<page> p, section from, bool own);
    std::vector<entry> m_entries; // never empty
    size_t m_at = 0;
};

} // namespace segno
