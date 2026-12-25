#pragma once

#include "ui/buttons.h"
#include "ui/tiles.h"
#include "ui/trouble.h"

namespace segno {

// All albums under headings, in one of Segno's five orders (REQ-BRW-03).
class albums_page : public page {
public:
    explicit albums_page(const page_tools& t);

    void shown() override { load(); }
    void changed(change c) override;
    void place(const rect& area) override;
    void draw_words(painter& p, const paints& c) override;

private:
    struct tabs : buttons {
        explicit tabs(albums_page& a);
        void lay(float left, float top);
        void draw(painter& p, const paints& c) override;
        void pressed(int index) override;
        albums_page& of;
        std::vector<float> words; // their widths
    };
    void load();
    void show();
    void lay();

    const page_tools& m_tools;
    album_list m_list;
    bool m_loaded = false, m_failed = false;
    rect m_count{};
    tabs m_tabs;
    tiles m_covers;
    trouble m_trouble;
};

} // namespace segno
