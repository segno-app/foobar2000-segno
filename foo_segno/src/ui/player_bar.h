#pragma once

#include "ui/buttons.h"

#include <functional>

namespace segno {

// The bar at the foot of every page. Its cover opens Now Playing.
class player_bar : public buttons {
public:
    explicit player_bar(std::function<void()> open_now_playing) : buttons(1), m_open(std::move(open_now_playing)) {}
    void place(const rect& area) override;
    void draw(painter& p, const paints& c) override;
    point cover() const { return centre(m_buttons[0].at); }

private:
    void pressed(int) override { m_open(); }
    std::function<void()> m_open;
};

} // namespace segno
