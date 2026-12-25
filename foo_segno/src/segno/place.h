#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>

namespace segno {

// A place in a song that runs on by the clock until Segno says something newer (REQ-CON-02).
struct running_place {
    using clock = std::chrono::steady_clock;
    int64_t ms = 0, duration = 0; // duration 0: unknown
    bool running = false;
    clock::time_point at{};

    int64_t now(clock::time_point time = clock::now()) const {
        const int64_t gone = running ? std::chrono::duration_cast<std::chrono::milliseconds>(time - at).count() : 0;
        const int64_t place = ms + std::max<int64_t>(gone, 0);
        return duration > 0 ? std::min(place, duration) : place;
    }
};

} // namespace segno
