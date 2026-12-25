#include "ui/waveform.h"

#include "look/measures.h"
#include "ui/facts.h"

#include <cmath>
#include <utility>

namespace segno {

using namespace measure;

int64_t waveform::duration() const {
    const auto& now = m_tools.segno.live().now;
    return now ? now->duration : 0;
}

int64_t waveform::shown_place() const { return m_drag ? *m_drag : std::clamp<int64_t>(m_tools.segno.place(), 0, duration()); }

int waveform::bars() const { return m_look == look::on_the_floor ? wave_values : std::max(1, static_cast<int>(width(area()) / wave_pitch)); }

void waveform::changed(change c) {
    if (c == change::connection && m_tools.segno.connection() == connection::online) m_back = true;
}

void waveform::ask() {
    m_unanswered = m_back = false;
    if (m_song.empty()) return;
    m_tools.segno.waveform(m_song, alive(), m_tools.answers<std::vector<float>>(alive(), [this, song = m_song](answer<std::vector<float>> a) {
        if (song != m_song) return;
        m_unanswered = !a.value && !a.gone;
        if (!a.value) return;
        m_values = std::move(*a.value);
        m_grown.to = 1;
    }));
}

float waveform::step(passed t) {
    const auto& l = m_tools.segno.live();
    if (const std::string song = l.now ? l.now->song_id : ""; song != m_song) {
        m_song = song;
        m_values.clear();
        m_grown.jump(0);
        m_drag = {};
        ask();
    } else if (m_unanswered && m_back) ask();
    float next = next_step(m_grown.step(t));
    if (l.state == live::state::playing && duration() > 0 && !m_drag) {
        // When the next bar is reached.
        const double each = static_cast<double>(duration()) / bars(), at = static_cast<double>(shown_place()) / each + 0.5;
        next = std::min(next, static_cast<float>((std::floor(at) + 1 - at) * each / 1000) + 0.005f);
    }
    return next;
}

int64_t waveform::place_at(point at) const {
    const float part = std::clamp((at.x - area().left) / std::max(1.f, width(area())), 0.f, 1.f);
    return static_cast<int64_t>(static_cast<double>(part) * static_cast<double>(duration()));
}

bool waveform::press(point at, mouse_press) {
    if (duration() <= 0) return false;
    m_drag = place_at(at);
    m_dragged = m_tools.segno.live().now->song_id;
    return true;
}

void waveform::drag(point at) {
    m_pointed = at;
    if (m_drag) m_drag = place_at(at);
}

void waveform::release(point at) {
    const auto& now = m_tools.segno.live().now;
    if (std::exchange(m_drag, {}) && now && now->song_id == m_dragged) m_tools.segno.seek(place_at(at));
}

bool waveform::key(const key_press& k) {
    if (!k.plain() || (k.code != VK_LEFT && k.code != VK_RIGHT)) return false;
    m_tools.segno.seek(std::clamp<int64_t>(shown_place() + (k.code == VK_RIGHT ? seek_step : -seek_step), 0, duration()));
    return true;
}

spoken waveform::told(int, int) const {
    const auto seconds = [](int64_t ms) { return static_cast<double>(ms) / 1000; };
    const auto& now = m_tools.segno.live().now;
    return {.is = spoken::role::slider, .id = now ? now->song_id : "", .name = L"Seek", .at = area(), .value = place_in_song(shown_place()) + L" of " + song_length(duration()),
        .now = seconds(shown_place()), .most = seconds(duration()), .step = seconds(seek_step)};
}

std::vector<float> waveform::in_parts(std::span<const float> values, int n) {
    std::vector<float> all(static_cast<size_t>(n), 0.f);
    if (values.empty()) return all;
    const size_t count = static_cast<size_t>(n);
    for (size_t k = 0; k < count; ++k) {
        const size_t from = k * values.size() / count, to = std::max(from + 1, (k + 1) * values.size() / count);
        all[k] = *std::ranges::max_element(values.subspan(from, to - from));
    }
    return all;
}

void waveform::draw(painter& p, const paints& c) {
    const rect& r = area();
    const bool floor = m_look == look::on_the_floor;
    if (!floor && !m_tools.segno.live().now) return;
    const int n = bars();
    const float pitch = floor ? width(r) / static_cast<float>(n) : wave_pitch, wide = floor ? pitch * wave_floor_bar : wave_bar;
    const float least = wide; // round, so never lower than wide
    const auto parts = in_parts(m_values, n);
    const float played = duration() > 0 ? static_cast<float>(shown_place()) / static_cast<float>(duration()) : 0;
    const bool pointed = m_pointed && duration() > 0 && (m_drag || inside(r, *m_pointed));
    const int under = pointed ? std::clamp(static_cast<int>((m_pointed->x - r.left) / pitch), 0, n - 1) : -1;
    float top = r.top; // of the bar under the mouse
    for (int k = 0; k < n; ++k) {
        const float v = parts[static_cast<size_t>(k)];
        const float high = std::max(least, v * v * v * height(r) * m_grown.x);
        const float x = r.left + static_cast<float>(k) * pitch + (pitch - wide) / 2;
        // On the floor the round ends below are under the window's edge.
        const rect box = floor ? rect{x, r.bottom - high, x + wide, r.bottom + wide} : at(x, centre(r).y - high / 2, wide, high);
        p.box(box, wide / 2, k == under ? c.ink : (static_cast<float>(k) + 0.5f) / static_cast<float>(n) < played ? c.accent : c.track);
        if (k == under) top = floor ? r.top : box.top;
    }
    if (pointed) {
        const float middle = std::clamp(r.left + (static_cast<float>(under) + 0.5f) * pitch, r.left + wave_time / 2, r.right - wave_time / 2);
        const rect words{middle - wave_time / 2, top - 22, middle + wave_time / 2, top - 4};
        if (floor) p.box(words, corner, c.round);
        p.text(type::minor, place_in_song(m_drag ? *m_drag : place_at(*m_pointed)), words, floor ? c.on_round : c.ink, side::middle);
    }
    if (stop() == 0) p.edge(floor ? grown(r, -2) : grown(r, 4), corner, focus_line, c.ink);
}

} // namespace segno
