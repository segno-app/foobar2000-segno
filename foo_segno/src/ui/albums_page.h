#pragma once

#include "ui/tab_line.h"
#include "ui/tiles.h"
#include "ui/trouble.h"

namespace segno {

// All albums under headings, in one of Segno's five orders (REQ-BRW-03).
class albums_page : public page {
public:
    explicit albums_page(const page_tools& t);

    std::wstring name() const override { return L"Albums"; }
    void shown() override { load(); }
    void changed(change c) override;
    void place(const rect& area) override;
    void draw_words(painter& p, const paints& c) override;

private:
    void load();
    void choose(album_order order);
    void show();
    void lay();

    const page_tools& m_tools;
    album_list m_list;
    bool m_loaded = false, m_failed = false; // loaded: all of it, not only the beginning
    int m_total = 0;                         // not known: 0. Every order has as many
    rect m_count{};
    tab_line m_tabs;
    tiles m_covers;
    trouble m_trouble;
};

} // namespace segno
