#include "ui/transport.h"

#include "look/measures.h"

namespace segno {

static float pause_shown(const live& l) { return l.state == live::state::playing ? 1.f : 0.f; }

transport::transport(const page_tools& t, look l) : buttons(5), m_tools(t), m_look(l), m_pause(pause_shown(t.segno.live()), 22) {}

float transport::step(passed t) { return std::min(buttons::step(t), next_step(m_pause.step(t))); }

void transport::lay(const rect& area, float play_x, float inner, float outer) {
    place(area);
    const float y = centre(area).y;
    const float middles[] = {play_x - outer, play_x - inner, play_x, play_x + inner, play_x + outer};
    for (int i = 0; i < 5; ++i) {
        const float side = i == play ? m_look.play : m_look.button;
        m_buttons[i].at = at(middles[i] - side / 2, y - side / 2, side, side);
    }
}

void transport::follow() {
    const auto& l = m_tools.segno.live();
    m_buttons[shuffle].on = l.dj ? !m_tools.leaving_album && l.now && !l.now->album_id.empty() : !l.entries.empty();
    m_buttons[repeat].on = l.dj ? !m_tools.leaving_album && l.now.has_value() : !l.entries.empty();
    m_buttons[previous].on = l.can_go_back;
    m_buttons[next].on = l.can_go_next;
    m_buttons[play].on = l.now.has_value() || !l.entries.empty();
    m_pause.to = pause_shown(l);
}

void transport::draw(painter& p, const paints& c) {
    const auto& l = m_tools.segno.live();
    constexpr wchar_t sign_shuffle = 0xE8B1, sign_previous = 0xE892, sign_next = 0xE893, sign_repeat = 0xE8EE, sign_repeat_one = 0xE8ED;
    constexpr wchar_t sign_dislike = 0xE8E0, sign_skip = 0xEB9D;
    const auto draw_one = [&](int i, wchar_t sign, float size, bool quiet, bool on) {
        const auto& b = m_buttons[i];
        draw_plate(p, c, i, on && !m_look.own_look);
        p.icon(sign, centre(b.at), size, !b.on ? c.ink_off : quiet && !on && b.hover.to < 1 ? c.ink_quiet : on ? c.chosen : c.ink_sign);
        if (on && m_look.own_look) p.disc({centre(b.at).x, centre(b.at).y + 16}, 2, c.chosen);
    };
    if (l.dj) draw_one(shuffle, sign_dislike, m_look.sign_quiet, true, false);
    else draw_one(shuffle, sign_shuffle, m_look.sign_quiet, true, l.shuffle);
    draw_one(previous, sign_previous, m_look.sign, false, false);
    draw_one(next, sign_next, m_look.sign, false, false);
    if (l.dj) draw_one(repeat, sign_skip, m_look.sign_quiet, true, false);
    else draw_one(repeat, l.repeat == live::repeat::one ? sign_repeat_one : sign_repeat, m_look.sign_quiet, true, l.repeat != live::repeat::off);

    const auto& b = m_buttons[play];
    const float radius = m_look.play / 2 * (m_look.own_look ? 1 + 0.06f * b.hover.x : 1);
    p.disc(centre(b.at), radius, b.on ? c.round : c.pill);
    if (b.hover.x > 0) {
        const painter::moved coming(p, b.hover.x, 0, 0);
        p.disc(centre(b.at), radius, c.round_pointed);
    }
    p.play_sign(centre(b.at), 0.9f * m_look.play_sign, m_pause.x, b.on ? c.on_round : c.ink_off);
    if (stop() == play) p.ring(centre(b.at), m_look.play / 2 + 3, measure::focus_line, 1, c.ink);
}

std::wstring transport::words_of(int index) const {
    const auto& l = m_tools.segno.live();
    switch (index) {
    case shuffle: return !l.dj ? L"Shuffle" : l.dj->name.empty() ? L"Dislike" : L"Dislike: skip this album and never play it on " + l.dj->name;
    case previous: return L"Previous";
    case next: return L"Next";
    case repeat:
        if (l.dj) return L"Skip album";
        return l.repeat == live::repeat::off ? L"Repeat" : l.repeat == live::repeat::all ? L"Repeat the queue" : L"Repeat this song";
    default: return l.state == live::state::playing ? L"Pause" : L"Play";
    }
}

// N and P are Now Playing's.
std::wstring transport::keys_of(int index) const {
    if (index == play) return L"Space";
    if (m_look.own_look && (index == previous || index == next)) return index == next ? L"N" : L"P";
    return index == repeat && m_tools.segno.live().dj ? L"Ctrl+Alt+Right" : L"";
}

std::wstring transport::name_of(int index) const { return index == shuffle && m_tools.segno.live().dj ? L"Dislike" : words_of(index); }

// Shuffle and Repeat say by themselves whether they are on (design guide §11). In their places a DJ's buttons are other ones, and
// Dislike is for the album that plays.
spoken transport::told(int stop, int row) const {
    spoken made = buttons::told(stop, row);
    const auto& l = m_tools.segno.live();
    if (stop != shuffle && stop != repeat) return made;
    if (l.dj) return made.id = stop == repeat ? "skip" : l.dj->id + ' ' + (l.now ? l.now->album_id : ""), made;
    made.is = spoken::role::toggle;
    made.chosen = stop == shuffle ? l.shuffle : l.repeat != live::repeat::off;
    return made;
}

// Held on Dislike or Skip Album, a key would go through album after album (REQ-QUE-07).
bool transport::key(const key_press& k) {
    const bool leaves = m_tools.segno.live().dj && (focused() == shuffle || focused() == repeat);
    return (k.again && leaves && k.plain() && (k.code == VK_SPACE || k.code == VK_RETURN)) || buttons::key(k);
}

void transport::skip(bool on) {
    if (const int to = on ? next : previous; m_buttons[to].on) pressed(to);
}

void transport::pressed(int index) {
    auto& s = m_tools.segno;
    const auto& l = s.live();
    if (l.dj && (index == shuffle || index == repeat)) return m_tools.leave_album(index == shuffle);
    switch (index) {
    case shuffle: s.shuffle(!l.shuffle); break;
    case previous: s.press(service::button::previous); break;
    case next: s.press(service::button::next); break;
    case repeat: s.repeat(l.repeat == live::repeat::off ? live::repeat::all : l.repeat == live::repeat::all ? live::repeat::one : live::repeat::off); break;
    default: s.press(l.state == live::state::playing ? service::button::pause : service::button::play);
    }
}

} // namespace segno
