#pragma once

#include "segno/service.h"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <span>
#include <thread>

namespace segno {

// A picture file as a square of side × side pixels, BGRA and premultiplied: its middle, when it is not square. Nothing: Windows cannot
// read it. Any thread that has COM.
std::optional<std::vector<uint32_t>> decode_cover(std::span<const uint8_t> file, int side);

// The way of a cover from Segno Core to the page: its bytes, then a worker that decodes them. The newest question comes first, because
// a list that scrolls fast wants what it shows now, and one that nobody waits for any more is dropped before each step.
//
// UI thread, except where it says otherwise.
class covers {
public:
    using pixels = std::vector<uint32_t>;
    // What came for a cover; called on any thread, once.
    using came = std::function<void(int32_t status, std::vector<uint8_t> file)>;
    // ask gets a cover's file, again: a new one, because the last was damaged; false when it cannot be asked for. later brings a function
    // to the UI thread.
    covers(std::function<bool(const cover_id&, int side, bool again, came)> ask, std::function<void(std::function<void()>)> later);
    ~covers() { stop(); }

    void find(const cover_id& id, int side, service::life life, done<pixels> then);
    void stop(); // drops all questions and waits for the workers

private:
    struct question {
        cover_id id;
        int side;
        service::life life;
        done<pixels> then;
        bool again = false;
        std::vector<uint8_t> file;
    };
    void go_on();
    void send(std::shared_ptr<question> q);
    void answer(const std::shared_ptr<question>& q, segno::answer<pixels> with); // any thread
    void work();

    const std::function<bool(const cover_id&, int, bool, came)> m_ask;
    const std::function<void(std::function<void()>)> m_later;
    std::vector<std::shared_ptr<question>> m_waiting; // the newest last
    int m_on_the_way = 0;

    std::mutex m_lock; // for the three below
    std::condition_variable m_more;
    std::deque<std::shared_ptr<question>> m_files;
    bool m_stopped = false;
    std::vector<std::thread> m_workers;
};

} // namespace segno
