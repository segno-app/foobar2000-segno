#pragma once

#include "ui/buttons.h"
#include "ui/frame_layout.h"
#include "ui/page.h"

namespace segno {

// The buttons at the right end of the bar: foobar2000's menu, the DJ with the name of the one that plays, Queues and Show Queue
// (REQ-QUE-06, design guide §7). Now Playing has them in its row, without Show Queue: there is no queue beside it.
class bar_tools : public buttons {
public:
    // last: which of them is the last one here. pressed: which one, and where it stands.
    bar_tools(const page_tools& t, tool last, std::function<void(tool, const rect&)> pressed) : buttons(static_cast<size_t>(last) + 1), m_tools(t), m_do(std::move(pressed)) {}

    void show(bool queue_open) { m_queue_open = queue_open; }
    void hold(std::optional<tool> one) { m_held = one; } // it has its plate while its flyout is open
    void lay(const rect& bar);
    // In a row: from right to left at these distances, the last one's middle at `end`. named: the DJ's name has room.
    void lay_row(float end, float middle, float apart, bool named);
    void draw(painter& p, const paints& c) override;
    spoken told(int stop, int row = -1) const override;

private:
    void pressed(int index) override { m_do(static_cast<tool>(index), m_buttons[index].at); }
    std::wstring words_of(int index) const override;
    std::wstring keys_of(int index) const override { return static_cast<tool>(index) == tool::show_queue ? L"Ctrl+Alt+Q" : L""; }

    const page_tools& m_tools;
    const std::function<void(tool, const rect&)> m_do;
    std::optional<tool> m_held;
    bool m_queue_open = false;
};

} // namespace segno
