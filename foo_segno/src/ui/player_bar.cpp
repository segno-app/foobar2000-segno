#include "ui/player_bar.h"

#include "look/measures.h"
#include "ui/facts.h"
#include "ui/menus.h"
#include "ui/playing.h"

#include <cmath>

namespace segno {

using namespace measure;

float until_next_second(const live& l, int64_t place) {
    return l.state == live::state::playing ? static_cast<float>(1000 - place % 1000) / 1000 + 0.005f : never;
}

player_bar::player_bar(const page_tools& t, std::function<void()> open_now_playing)
    : m_tools(t), m_open(std::move(open_now_playing)), m_song(*this),
      m_transport(t, {.play = player_play, .play_sign = 16, .sign = 16, .sign_quiet = 14, .button = player_button}),
      m_wave(t, waveform::look::in_the_bar), m_volume(t) {
    changed(change::live);
}

void player_bar::changed(change c) {
    if (c != change::live) return;
    m_transport.follow();
    // The volume is this computer's: while another device plays its name stands there.
    if (m_tools.segno.live().elsewhere.empty()) consist_of({&m_song, &m_transport, &m_wave, &m_volume});
    else consist_of({&m_song, &m_transport, &m_wave});
}

void player_bar::place(const rect& r) {
    part::place(r);
    const float w = width(r), y = centre(r).y;
    const bool narrow = w < player_narrow;
    m_cover_place = at(r.left + margin, y - player_cover / 2, player_cover, player_cover);
    m_song.lay(at(r.left + margin, y - player_cover / 2, narrow ? player_song_narrow : player_song, player_cover));
    const float wave = narrow ? std::max(0.f, std::floor((w - player_others) / wave_pitch) * wave_pitch) : player_wave;
    // Shuffle to Repeat, the time, the waveform, the time.
    const float left = narrow ? r.left + margin + player_song_narrow + 12 : r.left + std::floor((w - 312 - wave) / 2);
    m_transport.lay({left, r.top, left + 192, r.bottom}, left + 96, 44, 80);
    m_gone = {left + 208, r.top, left + 248, r.bottom};
    m_wave.place(at(left + 262, y - player_wave_high / 2, wave, player_wave_high));
    m_all = at(left + 262 + wave + 14, r.top, 40, height(r));
    const float loud = narrow ? player_volume_narrow : player_volume;
    m_volume.place(at(r.right - margin - loud, y - 12, loud, 24));
}

float player_bar::step(passed t) { return std::min(composite::step(t), until_next_second(m_tools.segno.live(), m_tools.segno.place())); }

void player_bar::draw_words(painter& p, const paints& c) {
    p.box(area(), 0, c.bar);
    p.box(at(area().left, area().top, width(area()), 1), 0, c.bar_line);
    const auto& l = m_tools.segno.live();
    if (l.now) {
        p.text(type::minor, place_in_song(m_wave.shown_place()), m_gone, c.ink_secondary, side::right);
        p.text(type::minor, song_length(l.now->duration), m_all, c.ink_secondary);
    }
    draw_where_it_plays(p, c, l, m_volume.area());
}

void draw_where_it_plays(painter& p, const paints& c, const live& l, const rect& loud) {
    constexpr wchar_t speaker = 0xE995;
    if (l.elsewhere.empty()) return p.icon(speaker, {loud.left - 22, centre(loud).y}, sign, c.ink_button);
    const rect device = at(loud.right - player_device, centre(loud).y - 16, player_device, 32);
    p.box(device, corner, c.plate);
    p.icon(playing_sign(l), {device.left + 20, centre(device).y}, sign, c.ink_button);
    p.text(type::body, l.elsewhere, {device.left + 38, device.top, device.right - 10, device.bottom}, c.ink);
}

menu player_bar::song::menu_at(std::optional<point>) { return playing_menu(of.m_tools); }

void player_bar::song::draw(painter& p, const paints& c) {
    const auto& now = of.m_tools.segno.live().now;
    of.m_cover.draw(p, c, of.m_cover_place, of.m_tools.covers, now ? now->cover : cover_id{});
    if (now) {
        const float left = of.m_cover_place.right + 12, y = centre(area()).y;
        p.text(type::strong, now->title, {left, y - 18, area().right, y + 1}, c.ink);
        p.text(type::minor, joined({now->artist, now->album}), {left, y + 1, area().right, y + 17}, c.ink_secondary);
    }
    draw_pointed(p, 0, of.m_cover_place, cover_corner(player_cover), c.plate_on);
    if (stop() == 0) p.edge(grown(area(), 4), corner, focus_line, c.ink);
}

} // namespace segno
