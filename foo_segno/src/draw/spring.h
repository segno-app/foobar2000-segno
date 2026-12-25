#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

namespace segno {

// The time that has gone since the last step. at_once: movements are at their end after it, because Windows' animations are off or
// nobody can see them (FB-UI-07); what only waits still takes its time.
struct passed {
    float seconds = 0;
    bool at_once = false;
};

// What step() of anything that moves gives back: after how many seconds it needs its next step. 0 is the next refresh of the
// screen; with never the clock sleeps (FB-Q-01).
constexpr float never = std::numeric_limits<float>::infinity();
constexpr float next_step(bool moving) { return moving ? 0 : never; }

// Slow at both ends, t from 0 to 1.
constexpr float ease_in_out(float t) { return t < 0.5f ? 4 * t * t * t : 1 - (2 - 2 * t) * (2 - 2 * t) * (2 - 2 * t) / 2; }
constexpr float ease_out(float t) { return 1 - (1 - t) * (1 - t) * (1 - t); } // quick at first

// A value that moves to its target like a damped spring. It keeps its speed when the target changes, so a movement can be
// redirected at any time without a jump.
struct spring {
    float x = 0, to = 0, v = 0;
    float speed = 18;     // higher is quicker
    float close = 0.002f; // the distance that counts as arrived
    float damping = 1;    // below 1 it swings past its target once

    spring() = default;
    explicit spring(float at, float speed = 18, float close = 0.002f, float damping = 1) : x(at), to(at), speed(speed), close(close), damping(damping) {}

    void go(float target, float at_speed, float with_damping = 1) { to = target, speed = at_speed, damping = with_damping; }
    void jump(float at) {
        x = to = at;
        v = 0;
    }

    // Returns true while it moves.
    bool step(passed t) {
        if (x == to && v == 0) return false;
        constexpr float slice = 1 / 240.f; // fine enough to stay stable at the speeds in use
        if (!t.at_once)
            for (float left = t.seconds; left > 0; left -= slice) {
                const float h = std::min(left, slice);
                v += (speed * speed * (to - x) - 2 * damping * speed * v) * h;
                x += v * h;
            }
        if (!t.at_once && (std::abs(to - x) >= close || std::abs(v) >= close * 20)) return true;
        jump(to);
        return false;
    }
};

} // namespace segno
