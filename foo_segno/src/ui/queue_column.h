#pragma once

#include "ui/part.h"

#include <functional>

namespace segno {

// The queue, beside the page or over it (REQ-QUE-01).
class queue_column : public part {
public:
    void lie_over_page(bool over) { m_over = over; }
    void draw(painter& p, const paints& c) override;

private:
    bool m_over = false;
};

// The queue's left edge. It cannot be seen, but dragged, and the arrow keys move it; a double click gives the usual width again
// (FB-UI-04).
class queue_edge : public part {
public:
    struct actions {
        std::function<void(float wider_by)> move; // from where the edge was at the start
        std::function<void()> begin, finish, reset;
    };
    explicit queue_edge(actions a) : m_do(std::move(a)) {}

    bool resizing() const override { return m_pointed || m_from; }

    float step(passed t) override;
    void draw(painter& p, const paints& c) override;
    void hover(std::optional<point> at) override;
    bool press(point at, bool twice) override;
    void drag(point at) override;
    void release(point at) override;
    void cancel() override;
    int stops() const override { return 1; }
    bool key(const key_press& k) override;

private:
    actions m_do;
    std::optional<float> m_from; // where the button went down
    bool m_dragged = false;      // and it is more than a click
    bool m_pointed = false;
    float m_rested = 0; // how long the mouse has been on it
};

} // namespace segno
