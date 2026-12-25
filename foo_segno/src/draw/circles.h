#pragma once

#include "draw/painter.h"
#include "draw/spring.h"

#include <cmath>
#include <utility>
#include <vector>

namespace segno {

// How far a circle has to grow from there to cover all of this.
inline float reach(point from, const rect& all) { return std::hypot(std::max(from.x - all.left, all.right - from.x), std::max(from.y - all.top, all.bottom - from.y)); }

// Looks that lie over each other on their way (FB-UI-07): each new one spreads as a circle over those before it, and one can turn round
// and shrink to where it came from. At most three are on their way at once; one more brings the oldest to its end. It knows times and
// places, and draws nothing.
template <class T>
class circles {
public:
    static constexpr size_t most = 3;
    struct pace {
        float seconds;
        float (*curve)(float); // from 0 to 1, for a time from 0 to 1
    };
    struct circle {
        T to;
        point from;
        pace in;
        float t = 0;
        float turned = 0; // how far it was when it turned round; 0: it grows
        bool grows() const { return turned == 0; }
        float part() const { return grows() ? in.curve(std::min(t, 1.f)) : turned * (1 - t) * (1 - t); } // of the way; 1 covers all
        float radius(const rect& all) const { return part() * reach(from, all); }
        bool most_seen() const { return (t > 0.5f) == grows(); }
    };

    explicit circles(T first) : m_under(std::move(first)) {}

    void begin(T to, point from, pace in) {
        make_room();
        m_circles.push_back({std::move(to), from, in});
    }
    // What lay under all of them shrinks away over this one.
    void uncover(T under, point from, pace out) {
        make_room();
        m_circles.insert(m_circles.begin(), {std::exchange(m_under, std::move(under)), from, out, 0, 1});
    }
    void turn(circle& c, pace out) {
        if (const float now = c.part(); now > 0) c.turned = now, c.t = 0, c.in = out;
        else std::erase_if(m_circles, [&](const circle& one) { return &one == &c; });
    }
    // One that shrinks grows again, from where it is.
    void turn_back(circle& c, pace in) {
        const float now = c.part();
        c.turned = 0, c.in = in, c.t = 0;
        for (float half = 0.5f; half > 0.001f; half /= 2)
            if (in.curve(c.t + half) <= now) c.t += half;
    }

    // What there is at the end.
    void finish() {
        while (!m_circles.empty()) end(m_circles.size() - 1);
    }
    bool step(passed t) { // true while it goes on
        if (t.at_once) finish();
        for (auto& one : m_circles) one.t += t.seconds / one.in.seconds;
        for (size_t i = m_circles.size(); i-- > 0;)
            if (i < m_circles.size() && m_circles[i].t >= 1) end(i);
        return moves();
    }
    bool moves() const { return !m_circles.empty(); }

    T& under() { return m_under; }
    const T& under() const { return m_under; } // what the circles spread over
    std::vector<circle>& all() { return m_circles; } // the newest last
    const std::vector<circle>& all() const { return m_circles; }
    // The one that all of it is on the way to.
    T& newest() { return const_cast<T&>(std::as_const(*this).newest()); }
    const T& newest() const {
        for (size_t i = m_circles.size(); i-- > 0;)
            if (m_circles[i].grows()) return m_circles[i].to;
        return m_under;
    }
    // What most of the panel shows: what stands outside of it goes with that.
    const T& seen() const {
        for (size_t i = m_circles.size(); i-- > 0;)
            if (m_circles[i].most_seen()) return m_circles[i].to;
        return m_under;
    }

private:
    void make_room() {
        if (m_circles.size() == most) end(0);
    }
    // One that grew covers those before it.
    void end(size_t i) {
        const auto last = m_circles.begin() + static_cast<ptrdiff_t>(i);
        if (!last->grows()) return void(m_circles.erase(last));
        m_under = std::move(last->to);
        m_circles.erase(m_circles.begin(), last + 1);
    }

    T m_under;
    std::vector<circle> m_circles;
};

} // namespace segno
