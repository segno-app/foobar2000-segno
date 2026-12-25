#pragma once

#include "ui/buttons.h"

#include <functional>

namespace segno {

// The buttons at the right end of the bar, the same over the pages and over Now Playing: foobar2000's menu and Show Queue
// (REQ-QUE-06). frame_layout.h keeps the places of the DJ and the queues.
class bar_tools : public buttons {
public:
    struct actions {
        std::function<void()> menu, toggle_queue;
    };
    explicit bar_tools(actions a) : buttons(button_count), m_do(std::move(a)) {}

    void show(bool queue_open) { m_queue_open = queue_open; }
    void lay(const rect& bar);
    void draw(painter& p, const paints& c) override;

private:
    enum { menu, show_queue, button_count };
    void pressed(int index) override { index == menu ? m_do.menu() : m_do.toggle_queue(); }
    std::wstring words_of(int index) const override { return index == menu ? L"Menu" : L"Queue (Ctrl+Alt+Q)"; }

    const actions m_do;
    bool m_queue_open = false;
};

} // namespace segno
