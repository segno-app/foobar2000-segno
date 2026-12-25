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

player_bar::player_bar(const page_tools& t, std::function<void()> open_now_playing, std::function<void(const rect&)> open_play_on)
    : m_tools(t), m_open(std::move(open_now_playing)), m_song(*this),
      m_transport(t, {.play = player_play, .play_sign = 16, .sign = 16, .sign_quiet = 14, .button = player_button}),
      m_wave(t, waveform::look::in_the_bar), m_output(t, std::move(open_play_on)) {
    consist_of({&m_song, &m_transport, &m_wave, &m_output});
    changed(change::live);
}

void player_bar::changed(change c) {
    m_wave.changed(c);
    if (c != change::live) return;
    m_song.lay();
    m_transport.follow();
    m_output.changed(c);
}

void player_bar::place(const rect& r) {
    part::place(r);
    const float w = width(r), y = centre(r).y;
    const bool narrow = m_narrow = w < player_narrow;
    m_cover_place = at(r.left + margin, y - player_cover / 2, player_cover, player_cover);
    // By the width alone and not by the words, so that no button moves from song to song.
    const float tile_left = r.left + margin - tile_around, room = w - 312 - 2 * (margin - tile_around + tile_most + tile_apart);
    const float free = std::floor((narrow ? w - player_others : room) / wave_pitch) * wave_pitch;
    const float wave = narrow ? std::max(0.f, free) : std::clamp(free, player_wave_least, player_wave);
    // Shuffle to Repeat, the time, the waveform, the time.
    const float left = narrow ? tile_left + tile_most_narrow + tile_apart : r.left + std::floor((w - 312 - wave) / 2);
    m_most = std::min(narrow ? tile_most_narrow : tile_most, left - tile_apart - tile_left);
    m_song.lay();
    m_transport.lay({left, r.top, left + 192, r.bottom}, left + 96, 44, 80);
    m_gone = {left + 208, r.top, left + 248, r.bottom};
    m_wave.place(at(left + 262, y - player_wave_high / 2, wave, player_wave_high));
    m_all = at(left + 262 + wave + 14, r.top, 40, height(r));
    m_output.lay(r.right - margin, y, {.volume = narrow ? player_volume_narrow : player_volume, .speaker = 22, .play_on = 67, .button = device_high});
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
}

std::wstring player_bar::song::name_of(int) const {
    const auto& now = of.m_tools.segno.live().now;
    return joined({L"Show Now Playing", now ? now->title : L"", now ? now->artist : L""});
}

menu player_bar::song::menu_at(std::optional<point>) { return playing_menu(of.m_tools); }

std::wstring player_bar::song::second_line() const {
    const auto& s = of.m_tools.segno;
    const std::wstring news = news_of_device(s.live(), s.place(), of.m_narrow);
    return news.empty() ? joined({s.live().now->artist, s.live().now->album}) : news;
}

void player_bar::song::lay() {
    const auto& now = of.m_tools.segno.live().now;
    rect r = of.m_cover_place;
    if (now) {
        const auto& p = of.m_tools.paint;
        const float words = std::ceil(std::max(p.text_width(type::strong, now->title), p.text_width(type::minor, second_line())));
        r = grown(r, tile_around);
        r.right = std::min(r.left + of.m_most, of.m_cover_place.right + tile_gap + words + (of.m_narrow ? tile_end_narrow : tile_end));
    }
    place(r), m_buttons[0].at = r;
}

void player_bar::song::draw(painter& p, const paints& c) {
    const auto& now = of.m_tools.segno.live().now;
    const rect &r = area(), &cover = of.m_cover_place;
    if (now) p.box(r, tile_corner, c.tile);
    of.m_cover.draw(p, c, cover, of.m_tools.covers, {now ? now->cover : cover_id{}});
    draw_pointed(p, 0, cover, cover_corner(player_cover), c.cover_dim);
    if (now) {
        const float left = cover.right + tile_gap, right = r.right - (of.m_narrow ? tile_end_narrow : tile_end), y = centre(r).y;
        p.text(type::strong, now->title, {left, y - 18, right, y + 1}, c.tile_ink);
        p.text(type::minor, second_line(), {left, y + 1, right, y + 17}, c.tile_second);
        p.edge(r, tile_corner, 1, c.tile_edge);
    }
    if (stop() == 0) p.edge(grown(r, 3), tile_corner + 3, focus_line, c.ink);
}

} // namespace segno
