#pragma once

#include "draw/lean.h"
#include "look/measures.h"
#include "ui/buttons.h"
#include "ui/page.h"

namespace segno {

// A large cover or an artist's picture that its music can be dragged from. With a button a click does something too.
// It leans away from the mouse (FB-UI-07).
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
    void hover(std::optional<point> at) override { buttons::hover(at), m_lean.go(m_tools.covers.one_flies() ? std::nullopt : at, area()); }
    void menu_opened() override { m_lean.go({}, area()); }
    float step(passed t) override { return std::min(buttons::step(t), m_lean.step(t)); }
    void draw(painter&, const paints&) override {} // its page does, in this
    tilt leans() const { return m_lean.now(); }
    void leaned(painter& p, const std::function<void()>& draw) const {
        if (m_lean.flat()) draw();
        else p.turned(centre(area()), m_lean.now(), measure::cover_away * width(area()), draw);
    }

protected:
    void pressed(int) override {}
    const page_tools& m_tools;
    lean m_lean;

private:
    const std::function<std::optional<dragged>()> m_music;
    drag_start m_drag;
};

} // namespace segno
