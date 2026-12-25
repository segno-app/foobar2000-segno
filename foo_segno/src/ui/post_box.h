#pragma once

#include <deque>
#include <functional>
#include <memory>
#include <mutex>

namespace segno {

// The way back for whatever arrives late: a picture, a list, a change that foobar2000 reports. What is posted runs on the UI thread,
// and the panel draws its next frame after it; posting a function that does nothing asks for a frame only.
//
// The window makes it, the frame hands it to the pages, and whoever loads something shares it: it may outlive all of them. After
// the window has closed it, everything posted is dropped.
class post_box {
public:
    // ring is called for every letter, on the thread that posts, and has to bring about one deliver().
    explicit post_box(std::function<void()> ring) : m_ring(std::move(ring)) {}

    // Any thread. When `to` is gone by the time of delivery, the letter is dropped: for a part that is part::alive().
    void post(std::weak_ptr<const void> to, std::function<void()> what);

    // UI thread.
    void deliver();
    void close();

private:
    struct letter {
        std::weak_ptr<const void> to;
        std::function<void()> what;
    };
    std::mutex m_lock; // for all below
    std::function<void()> m_ring;
    std::deque<letter> m_letters;
};

} // namespace segno
