#include "ui/output.h"

#include "look/measures.h"
#include "ui/facts.h"
#include "ui/flyout.h"
#include "ui/playing.h"

#include <cmath>

namespace segno {

using namespace measure;

constexpr const wchar_t* this_one = L"This PC";
constexpr float dot = 6;

static const live::device* own_device(const live& l) {
    const auto own = std::ranges::find(l.devices, true, &live::device::here);
    return own == l.devices.end() ? nullptr : &*own;
}

output::output(const page_tools& t, bool in_player_bar, std::function<void(const rect&)> open)
    : m_tools(t), m_in_player_bar(in_player_bar), m_open(std::move(open)), m_device(*this), m_volume(t) {
    changed(change::live);
}

void output::changed(change c) {
    if (c != change::live) return;
    const bool on_volume = focused() == 1;
    // The volume is this computer's only.
    if (!device_of(m_tools.segno.live())) consist_of({&m_device, &m_volume});
    else consist_of({&m_device});
    if (on_volume && stops() == 1) focus(0);
    lay(m_right, m_middle, m_narrow);
}

std::wstring output::name_to_show() const {
    const auto device = device_of(m_tools.segno.live());
    return !device || (m_narrow && !m_in_player_bar) ? L"" : device->name;
}

void output::lay(float right, float middle, bool narrow) {
    m_right = right, m_middle = middle, m_narrow = narrow;
    const float loud = narrow && m_in_player_bar ? player_volume_narrow : player_volume, all = loud + device_more, top = middle - device_high / 2;
    m_volume.place(at(right - loud, middle - 12, loud, 24));
    if (!device_of(m_tools.segno.live())) m_device.lay(at(right - all, top, device_high, device_high));
    else if (m_in_player_bar) m_device.lay(at(right - all, top, all, device_high));
    else {
        const std::wstring name = name_to_show();
        const float words = name.empty() ? 0 : device_gap + std::min(device_name, std::ceil(m_tools.paint.text_width(type::facts, name)));
        const float wide = std::max(device_least, 2 * device_side + dot + device_gap + sign + words);
        m_device.lay(at(right - wide, top, wide, device_high));
    }
    place({m_device.area().left, top, right, top + device_high});
}

void output::draw_words(painter& p, const paints& c) {
    constexpr wchar_t speaker = 0xE995;
    if (stops() > 1) p.icon(speaker, {m_volume.area().left - 22, m_middle}, sign, c.ink_button);
}

std::wstring output::device_button::words_of(int) const {
    const auto device = device_of(of.m_tools.segno.live());
    return std::wstring(L"Play on: ") + (device ? device->name + (device->offline ? L", offline" : device->plays ? L", playing" : L", paused") : this_one);
}

void output::device_button::draw(painter& p, const paints& c) {
    const rect& r = area();
    const auto device = device_of(of.m_tools.segno.live());
    if (!device) {
        draw_plate(p, c, 0, false);
        const auto* const own = own_device(of.m_tools.segno.live());
        return p.icon(device_sign(own ? own->kind : device_kind::desktop), centre(r), sign, c.ink_button);
    }
    p.box(r, corner, device->plays ? c.device : device->offline ? c.pane : c.plate);
    p.edge(r, corner, 1, device->plays ? c.device_edge : device->offline ? c.bar_line : c.plate_on);
    draw_plate(p, c, 0, false);
    const colour& ink = device->offline ? c.ink_quiet : c.ink_button;
    const std::wstring name = of.name_to_show();
    const float before = dot + device_gap + sign; // the dot and the sign
    const float words = name.empty() ? 0 : std::min(std::ceil(p.text_width(type::facts, name)), width(r) - 2 * device_side - before - device_gap);
    const float y = centre(r).y;
    float x = std::round(centre(r).x - (before + (words > 0 ? device_gap + words : 0)) / 2);
    const point middle{x + dot / 2, y};
    if (device->offline) p.ring(middle, dot / 2 - 0.75f, 1.5f, 1, c.ink_off);
    else if (device->plays) p.disc(middle, dot, c.device_edge), p.disc(middle, dot / 2, c.accent);
    else p.disc(middle, dot / 2, c.ink_off);
    x += dot + device_gap;
    p.icon(device_sign(device->kind), {x + sign / 2, y}, sign, ink);
    if (words > 0) p.text(type::facts, name, {x + sign + device_gap, r.top, x + sign + device_gap + words, r.bottom}, ink);
}

// ---- Its flyout -------------------------------------------------------------------------------------------------------

flyout_look devices_look() { return {.head = L"Play on", .wide = devices_wide, .row = device_row, .picture = device_picture}; }

flyout_content devices_of(service& s) {
    const live& l = s.live();
    flyout_content all;
    const auto away = device_of(l);
    if (away && !away->offline) all.note = L"Volume is set on " + away->name + L" while it plays.";
    const bool one_plays = std::ranges::any_of(l.devices, &live::device::plays);
    for (const auto& d : l.devices) {
        const bool current = one_plays ? d.plays : d.here && !away;
        flyout_row row{.id = d.id, .words = d.here ? this_one : d.name};
        if (current && l.now) row.aside = l.state == live::state::playing ? L"Playing" : L"Paused";
        row.run = [&s, id = d.id, current] { if (!current) s.play_on(id); };
        row.picture = [current, kind = d.kind](painter& p, const paints& c, const rect& r) {
            p.disc(centre(r), device_picture / 2, current ? c.ink : c.plate_on);
            p.icon(device_sign(kind), centre(r), sign_back, current ? c.over : c.ink);
        };
        row.waits = l.moving_to == d.id;
        row.checked = current && !row.waits;
        all.rows.push_back(std::move(row));
    }
    return all;
}

std::wstring news_of_device(const live& l, int64_t place) {
    if (!l.moving_to.empty()) {
        const auto to = std::ranges::find(l.devices, l.moving_to, &live::device::id);
        if (to != l.devices.end()) return to->here ? L"Starting on this PC…" : L"Moving to " + to->name + L"…";
    }
    return l.lost ? l.lost->name + L" is offline · stopped at " + place_in_song(place) : L"";
}

} // namespace segno
