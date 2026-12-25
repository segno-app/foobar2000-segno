#pragma once

#include "ui/buttons.h"
#include "ui/page.h"

namespace segno {

// A large cover or an artist's picture that its music can be dragged from. With a button a click does something too.
class music_handle : public buttons {
public:
    music_handle(const page_tools& t, size_t count, std::function<std::optional<dragged>()> music) : buttons(count), m_tools(t), m_music(std::move(music)) {}
    bool press(point at, mouse_press c) override {
        m_drag.press(at, m_music());
        return buttons::press(at, c), true;
    }
    void drag(point at) override {
        if (!m_drag.drag(at, m_tools)) buttons::drag(at);
    }
    void release(point at) override { m_drag.over(), buttons::release(at); }
    void cancel() override { m_drag.over(), buttons::cancel(); }
    void draw(painter&, const paints&) override {} // its page does

protected:
    void pressed(int) override {}
    const page_tools& m_tools;

private:
    const std::function<std::optional<dragged>()> m_music;
    drag_start m_drag;
};

} // namespace segno
