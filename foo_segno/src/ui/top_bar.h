#pragma once

#include "ui/buttons.h"
#include "ui/page_stack.h"

#include <functional>

namespace segno {

// The left of the bar over the pages: Back and the sections (REQ-BRW-01).
class top_bar : public buttons {
public:
    struct actions {
        std::function<void()> back;
        std::function<void(section)> open;
    };
    top_bar(const painter& p, actions a);

    void show(section marked, bool can_go_back);
    rect lay(const rect& bar, float dj_words); // gives the place that is left for the search
    void draw(painter& p, const paints& c) override;
    spoken told(int stop, int row = -1) const override;

private:
    enum { back, first_section, button_count = first_section + section_count };
    void pressed(int index) override;
    std::wstring words_of(int index) const override { return index == back ? L"Back" : L""; }
    std::wstring keys_of(int index) const override { return index == back ? L"Alt+Left" : L""; }
    std::wstring name_of(int index) const override;

    const actions m_do;
    std::vector<float> m_words; // the sections' widths
    section m_marked = section::home;
};

} // namespace segno
