#pragma once

#include "ui/buttons.h"
#include "ui/page_stack.h"

#include <functional>

namespace segno {

// The bar over the pages: Back, the sections, and Show Queue (REQ-BRW-01, REQ-QUE-06). frame_layout.h keeps the places of the
// search, the menu, the DJ and the queues.
class top_bar : public buttons {
public:
    struct actions {
        std::function<void()> back;
        std::function<void(section)> open;
        std::function<void()> toggle_queue;
    };
    top_bar(const painter& p, actions a);

    void show(section marked, bool can_go_back, bool queue_open);
    void place(const rect& area) override;
    void draw(painter& p, const paints& c) override;

private:
    enum { back, first_section, show_queue = first_section + section_count, button_count };
    void pressed(int index) override;

    actions m_do;
    std::vector<float> m_words; // the sections' widths
    section m_marked = section::home;
    bool m_queue_open = false;
};

// The same bar in Now Playing: closing it stands in the place of Back, Show Queue where it always is.
class now_playing_bar : public buttons {
public:
    struct actions {
        std::function<void()> close, show_queue;
    };
    explicit now_playing_bar(actions a) : buttons(2), m_do(std::move(a)) {}
    void place(const rect& area) override;
    void draw(painter& p, const paints& c) override;

private:
    enum { close, show_queue };
    void pressed(int index) override;
    actions m_do;
};

} // namespace segno
