#pragma once

#include "ui/buttons.h"
#include "ui/page_stack.h"

#include <functional>

namespace segno {

// The bar over the pages: Back, the sections, foobar2000's menu and Show Queue (REQ-BRW-01, REQ-QUE-06). frame_layout.h keeps the
// places of the search, the DJ and the queues.
class top_bar : public buttons {
public:
    struct actions {
        std::function<void()> back;
        std::function<void(section)> open;
        std::function<void()> menu, toggle_queue;
    };
    top_bar(const painter& p, actions a);

    void show(section marked, bool can_go_back, bool queue_open);
    void place(const rect& area) override;
    void draw(painter& p, const paints& c) override;

private:
    enum { back, first_section, menu = first_section + section_count, show_queue, button_count };
    void pressed(int index) override;
    std::wstring words_of(int index) const override;

    actions m_do;
    std::vector<float> m_words; // the sections' widths
    section m_marked = section::home;
    bool m_queue_open = false;
};

} // namespace segno
