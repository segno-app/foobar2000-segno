#pragma once

#include "ui/page.h"

namespace segno {

// foobar2000's volume as a bar: press and drag, the wheel, or the arrow keys.
class volume : public part {
public:
    explicit volume(const page_tools& t) : m_tools(t) {}
    void draw(painter& p, const paints& c) override;
    bool press(point at, mouse_press c) override;
    void drag(point at) override;
    void wheel(float notches) override { by(notches * 0.05f); }
    int stops() const override { return 1; }
    bool key(const key_press& k) override;

private:
    void by(float more) { m_tools.segno.set_volume(std::clamp(m_tools.segno.volume() + more, 0.f, 1.f)); }
    const page_tools& m_tools;
};

} // namespace segno
