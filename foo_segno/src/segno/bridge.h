#pragma once

#include <nlohmann/json_fwd.hpp>
#include <segno_bridge.h>

#include <atomic>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace segno {

// segno_bridge.dll's functions, as its header describes them. Tests bring their own.
struct bridge_functions {
    decltype(&segno_open) open;
    decltype(&segno_close) close;
    decltype(&segno_start) start;
    decltype(&segno_request) request;
    decltype(&segno_press) press;
    decltype(&segno_player_event) player_event;
    decltype(&segno_stream_open) stream_open;
    decltype(&segno_stream_size) stream_size;
    decltype(&segno_stream_read) stream_read;
    decltype(&segno_stream_seek) stream_seek;
    decltype(&segno_stream_cancel) stream_cancel;
    decltype(&segno_stream_close) stream_close;
};
// Loaded while the component runs and not linked: without the DLL foobar2000 would not load the component at all, and nobody would
// know why. Nothing: it is missing, or not the one that belongs to this component.
std::optional<bridge_functions> load_bridge(const std::wstring& dll);

// The one connection to Segno Core. Any thread, except where it says otherwise.
class bridge {
public:
    // On the bridge's threads, one for each: has to return soon.
    struct hears {
        std::function<void(std::string_view json)> update, player;
        std::function<void(const std::string&)> problem; // for the console
    };
    explicit bridge(hears to) : m_to(std::move(to)) {}
    bridge(const bridge&) = delete;
    bridge& operator=(const bridge&) = delete;

    bool open(const bridge_functions& f, const nlohmann::json& config); // once, before all others
    // Waits for longest_ms at most. True: no callback runs any more, so all that they use may go.
    bool close(uint32_t longest_ms);
    bool is_open() const { return m_bridge != nullptr; }
    const bridge_functions& functions() const { return m_functions; }

    bool start(const nlohmann::json& sign_in);
    // The answer comes on a thread of the bridge, once, perhaps before this returns; it is not called at all when the answer is 0.
    using answered = std::function<void(int32_t status, std::string_view json, std::span<const uint8_t> bytes)>;
    uint64_t ask(const nlohmann::json& request, answered then);
    uint64_t press(const nlohmann::json& what); // the number that its "pressed" has, or 0: nothing was done
    void tell(segno_player_event_kind kind, uint64_t start, uint64_t value);
    segno_stream* open_song(uint64_t start);

private:
    static void on_update(void* self, const char* json);
    static void on_player(void* self, const char* json);
    static void on_answer(void* self, uint64_t number, int32_t status, const char* json, const uint8_t* bytes, size_t count);
    template <class F>
    void guarded(const char* where, F&& f) noexcept; // an exception must not reach the bridge

    const hears m_to;
    bridge_functions m_functions{};
    segno_bridge* m_bridge = nullptr;
    std::mutex m_lock; // for the two below
    std::map<uint64_t, answered> m_asked;
    uint64_t m_number = 0;
};

} // namespace segno
