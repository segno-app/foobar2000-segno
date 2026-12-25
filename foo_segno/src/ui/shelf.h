#pragma once

#include "ui/buttons.h"
#include "ui/tiles.h"

namespace segno {

// A heading, arrows that lead through the covers, and the covers. Without covers it takes no room (REQ-BRW-02).
class shelf : public composite {
public:
    shelf(const page_tools& t, std::wstring title, tiles::look l, tiles::actions a);

    tiles& covers() { return m_covers; }
    float lay(float left, float top, float width); // gives its height
    void name(const tile* t); // beside the heading; nothing: it goes, a little later

    float step(passed t) override;

protected:
    void draw_words(painter& p, const paints& c) override;

private:
    struct arrows : buttons {
        explicit arrows(shelf& s) : buttons(2), of(s) {}
        void place(const rect& area) override;
        int stops() const override { return m_buttons[0].on || m_buttons[1].on ? 2 : 0; }
        void draw(painter& p, const paints& c) override;
        void show();
        void pressed(int index) override;
        std::wstring words_of(int index) const override { return index ? L"Next" : L"Previous"; }
        std::wstring name_of(int index) const override { return words_of(index) + L" in " + of.m_title; }
        shelf& of;
    };
    std::wstring m_title;
    float m_title_width;
    bool m_with_names;
    tiles m_covers;
    arrows m_arrows;
    rect m_in{}; // without the plates of the covers
    // The name of a cover without words, beside the heading. It stays over the gap between two covers.
    std::wstring m_name;
    spring m_name_seen{0, 40};
    float m_name_leaves = never;
};

} // namespace segno
