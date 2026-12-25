#include "segno/bridge.h"

#include <nlohmann/json.hpp>
#include <windows.h>

namespace segno {

std::optional<bridge_functions> load_bridge(const std::wstring& dll) {
    // Only this file and Windows' own: nothing that lies beside foobar2000 is taken for one of them.
    const HMODULE module = LoadLibraryExW(dll.c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!module) return std::nullopt;
    bridge_functions f{};
    bool whole = true;
    const auto find = [&]<class T>(T& to, const char* name) {
        to = reinterpret_cast<T>(reinterpret_cast<void*>(GetProcAddress(module, name)));
        whole = whole && to;
    };
    find(f.open, "segno_open");
    find(f.close, "segno_close");
    find(f.start, "segno_start");
    find(f.request, "segno_request");
    find(f.press, "segno_press");
    find(f.player_event, "segno_player_event");
    find(f.stream_open, "segno_stream_open");
    find(f.stream_size, "segno_stream_size");
    find(f.stream_read, "segno_stream_read");
    find(f.stream_seek, "segno_stream_seek");
    find(f.stream_cancel, "segno_stream_cancel");
    find(f.stream_close, "segno_stream_close");
    return whole ? std::optional(f) : std::nullopt; // stays loaded until the process ends, like the bridge itself
}

template <class F>
void bridge::guarded(const char* where, F&& f) noexcept {
    try {
        f();
    } catch (const nlohmann::json::exception& e) {
        // Its number only: the text can hold what stood in the JSON.
        m_to.problem(std::string(where) + " was not understood (" + std::to_string(e.id) + ")");
    } catch (const std::exception& e) {
        m_to.problem(std::string(where) + ": " + e.what());
    } catch (...) {
        m_to.problem(where);
    }
}

void bridge::on_update(void* self, const char* json) {
    const auto& b = *static_cast<bridge*>(self);
    static_cast<bridge*>(self)->guarded("an update", [&] { b.m_to.update(json); });
}

void bridge::on_player(void* self, const char* json) {
    const auto& b = *static_cast<bridge*>(self);
    static_cast<bridge*>(self)->guarded("a command", [&] { b.m_to.player(json); });
}

void bridge::on_answer(void* self, uint64_t number, int32_t status, const char* json, const uint8_t* bytes, size_t count) {
    auto& b = *static_cast<bridge*>(self);
    b.guarded("an answer", [&] {
        answered then;
        {
            const std::lock_guard lock(b.m_lock);
            const auto asked = b.m_asked.find(number);
            if (asked == b.m_asked.end()) return;
            then = std::move(asked->second);
            b.m_asked.erase(asked);
        }
        then(status, json ? json : "", {bytes, bytes ? count : 0});
    });
}

bool bridge::open(const bridge_functions& f, const nlohmann::json& config) {
    m_functions = f;
    const segno_callbacks callbacks{this, on_update, on_player, on_answer};
    m_bridge = f.open(config.dump().c_str(), &callbacks);
    return is_open();
}

bool bridge::close(uint32_t longest_ms) { return !m_bridge || m_functions.close(m_bridge, longest_ms); }

bool bridge::start(const nlohmann::json& sign_in) { return m_bridge && m_functions.start(m_bridge, sign_in.dump().c_str()); }

uint64_t bridge::ask(const nlohmann::json& request, answered then) {
    if (!m_bridge) return 0;
    const std::string text = request.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    uint64_t number;
    {
        const std::lock_guard lock(m_lock);
        number = ++m_number;
        m_asked.emplace(number, std::move(then));
    }
    if (m_functions.request(m_bridge, number, text.c_str())) return number;
    const std::lock_guard lock(m_lock);
    m_asked.erase(number);
    return 0;
}

uint64_t bridge::press(const nlohmann::json& what) {
    return !m_bridge ? 0 : m_functions.press(m_bridge, what.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace).c_str());
}

void bridge::tell(segno_player_event_kind kind, uint64_t start, uint64_t value) {
    if (m_bridge) m_functions.player_event(m_bridge, kind, start, value);
}

segno_stream* bridge::open_song(uint64_t start) { return m_bridge ? m_functions.stream_open(m_bridge, start) : nullptr; }

} // namespace segno
