#pragma once

#include "ui/buttons.h"
#include "ui/queue_list.h"

#include <functional>

namespace segno {

// The queue, beside the page or over it (REQ-QUE-01).
class queue_column : public composite {
public:
    queue_column(const page_tools& t, std::function<void(const rect&)> start_dj);
    void changed(change c);
    void lie_over_page(bool over) { m_over = over; }
    void place(const rect& area) override;
    void draw(painter& p, const paints& c) override;
    std::wstring name() const override { return L"Queue"; }
    // As in queue_list.h; an empty queue takes music anywhere in it.
    void carry(std::optional<point> at, const dragged& what);
    void drop(const dragged& what);

private:
    struct start : buttons { // while nothing is queued
        explicit start(std::function<void(const rect&)> f) : buttons(1), open(std::move(f)) {}
        void lay(const rect& r) { place(r), m_buttons[0].at = r; }
        void draw(painter& p, const paints& c) override;
        void pressed(int) override { open(area()); }
        std::wstring name_of(int) const override;
        const std::function<void(const rect&)> open;
    };
    rect empty_place() const;
    const page_tools& m_tools;
    start m_start;
    bool m_adds = false; // what is carried over it would be the first
    queue_list m_list;
    std::string m_queue; // whose songs are shown
    bool m_over = false;
};

// The queue's left edge. It cannot be seen, but dragged, and the arrow keys move it; a double click gives the usual width again
// (FB-UI-04).
class queue_edge : public part {
public:
    struct widths {
        float now, least, most;
    };
    struct actions {
        std::function<void(float wider_by)> move; // from where the edge was at the start
        std::function<void()> begin, finish, reset;
        std::function<widths()> width;
    };
    explicit queue_edge(actions a) : m_do(std::move(a)) {}

    bool resizing() const override { return m_pointed || m_from; }

    float step(passed t) override;
    void draw(painter& p, const paints& c) override;
    void hover(std::optional<point> at) override;
    bool press(point at, mouse_press c) override;
    void drag(point at) override;
    void release(point at) override;
    void cancel() override;
    int stops() const override { return 1; }
    bool key(const key_press& k) override;
    spoken told(int stop, int row = -1) const override;
    void set(int, double width) override { widen(static_cast<float>(width) - m_do.width().now); }

private:
    void widen(float by);
    actions m_do;
    std::optional<float> m_from; // where the button went down
    bool m_dragged = false;      // and it is more than a click
    bool m_pointed = false;
    float m_rested = 0; // how long the mouse has been on it
};

} // namespace segno
