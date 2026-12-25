#pragma once

#include "ui/buttons.h"
#include "ui/frame_layout.h"
#include "ui/page.h"

namespace segno {

// The buttons at the right end of the bar, the same over the pages and over Now Playing: foobar2000's menu, the DJ with the name of the
// one that plays, Queues and Show Queue (REQ-QUE-06, design guide §7).
class bar_tools : public buttons {
public:
    // pressed: which one, and where it stands.
    bar_tools(const page_tools& t, std::function<void(tool, const rect&)> pressed) : buttons(static_cast<size_t>(tool::count)), m_tools(t), m_do(std::move(pressed)) {}

    void show(bool queue_open) { m_queue_open = queue_open; }
    void hold(std::optional<tool> one) { m_held = one; } // it has its plate while its flyout is open
    void lay(const rect& bar);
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
