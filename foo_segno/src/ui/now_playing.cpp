#include "ui/now_playing.h"

#include "look/measures.h"
#include "ui/album_view.h"
#include "ui/artist_view.h"
#include "ui/facts.h"
#include "ui/frame_layout.h"
#include "ui/menus.h"
#include "ui/player_bar.h"
#include "ui/playing.h"
#include "ui/queue_lines.h"

#include <cmath>

namespace segno {

using namespace measure;

now_playing::now_playing(const page_tools& t, std::function<void()> close)
    : m_tools(t), m_close(std::move(close)), m_cover(*this),
      m_artist(t, type::heading, [&t](const credit_part& to) { t.open(std::make_unique<artist_view>(t, to.artist_id, to.text)); }),
      m_album(t, type::row, [&t](const credit_part&) {
          if (const auto& now = t.segno.live().now)
              t.open(std::make_unique<album_view>(t, album{.id = now->album_id, .name = now->album, .artist_name = now->artist, .year = now->year, .cover = now->cover}));
      }),
      m_stars(t), m_list(t, {song_row, type::row, type::row_strong, type::facts, 32, 56, 0.5f}, queue_actions(t, m_list)),
      m_transport(t, {.play = playing_play, .play_sign = 24, .sign = 22, .sign_quiet = 18, .button = playing_button, .own_look = true}),
      m_wave(t, waveform::look::on_the_floor) {
    m_album.colour(links::ink::secondary);
    // The waveform first: what stands above it gets the mouse where both are.
    consist_of({&m_wave, &m_cover, &m_artist, &m_album, &m_stars, &m_list, &m_transport});
    changed(change::live);
}

void now_playing::shown() { show_list(true); }

void now_playing::show_list(bool other_music) {
    const auto& l = m_tools.segno.live();
    const auto part = playing_part(l);
    const std::string now = l.queue_id + (part.first < part.second ? l.entries[part.first].song_id : "");
    other_music |= std::exchange(m_shown, now) != now;
    m_list.show(part_lines(l, part), l.current < 0 ? std::nullopt : std::optional(static_cast<size_t>(l.current)), playing_sign(l), other_music);
}

void now_playing::changed(change c) {
    if (c == change::rating && m_tools.segno.live().now && m_tools.segno.rated().id == m_tools.segno.live().now->album_id)
        m_stars.show(m_tools.segno.rated().id, m_tools.segno.rated().rating);
    if (c != change::live) return;
    const auto& now = m_tools.segno.live().now;
    m_transport.follow();
    m_artist.show(now ? credit{{now->artist, now->artist_id}} : credit{});
    m_album.show(!now ? credit{} : now->year ? credit{{now->album, now->album_id}, {L" · " + std::to_wstring(now->year), {}}} : credit{{now->album, now->album_id}});
    m_stars.show(now ? now->album_id : "", now ? now->album_rating : 0);
    show_list(false);
    lay();
}

void now_playing::place(const rect& r) {
    part::place(r);
    lay();
}

void now_playing::lay() {
    const rect& r = area();
    if (width(r) <= 0) return;
    const float w = width(r), high = r.bottom + caption;
    const float wave = std::clamp(std::round(high * playing_wave_share), playing_wave_least, playing_wave_most);
    const float gap = w >= playing_narrow ? playing_gap : playing_gap_narrow, sides = 2 * playing_side;
    const float side = std::max(playing_low / 4, std::min({playing_cover_most, w - playing_words_least - gap - sides, high - playing_others - wave}));
    const float words = std::min(playing_words_most, w - sides - gap - side);
    const float left = std::round((w - side - gap - words) / 2), x = left + side + gap, right = x + words;
    m_cover.lay(at(left, playing_top, side, side));

    m_low = words < playing_low;
    float y = playing_top - 17;
    const float line = m_low ? 60.f : 80.f;
    m_title = {x - 3, y, right, y + line};
    m_artist.lay(x, y += line - 2, words, 30);
    m_album.lay(x, y += 30 + page_facts_gap, words - stars::wide() - page_top, 24);
    m_stars.place(at(right - stars::wide(), y, stars::wide(), 24));
    y += 24 + page_songs_gap;
    m_list.place({x - plate_out, y, right + plate_out, std::max(y, playing_top + side)});

    const float controls = playing_top + side + playing_controls_gap;
    m_gone = at(left, controls + 18, 80, 20);
    m_all = at(right - 80, controls + 18, 80, 20);
    const float middle = w / 2, reach = 2 * playing_apart + playing_button / 2;
    m_transport.lay({middle - reach, controls - 2, middle + reach, controls + playing_controls + 2}, middle, playing_apart, 2 * playing_apart);
    m_wave.place({0, r.bottom - wave, w, r.bottom});
    m_scroll.place(r, height(r));
}

menu now_playing::menu_at(std::optional<point> at) {
    if (menu made = page::menu_at(at); !made.empty()) return made;
    const bool on_words = at && inside({m_title.left, m_title.top, m_title.right, m_album.area().bottom}, *at);
    return !at || inside(m_cover.area(), *at) || on_words ? playing_menu(m_tools) : menu{};
}

light_place now_playing::light() const { return {.shaded = m_cover.area()}; }

float now_playing::step(passed t) { return std::min(composite::step(t), until_next_second(m_tools.segno.live(), m_tools.segno.place())); }

void now_playing::draw_words(painter& p, const paints& c) {
    const auto& now = m_tools.segno.live().now;
    if (!now) return p.text(type::heading, L"Nothing plays", m_title, c.ink);
    p.text(m_low ? type::song_title_low : type::song_title, now->title, m_title, c.ink);
    p.text(type::body, place_in_song(m_wave.shown_place()), m_gone, c.ink_button);
    p.text(type::body, song_length(now->duration), m_all, c.ink_button, side::right);
}

void now_playing::large_cover::draw(painter& p, const paints& c) {
    const auto& now = of.m_tools.segno.live().now;
    cover.draw(p, c, area(), of.m_tools.covers, now ? now->cover : cover_id{});
    if (stop() == 0) p.edge(grown(area(), 4), cover_corner(width(area())) + 4, focus_line, c.ink);
}

// ---- The bar over it --------------------------------------------------------------------------------------------------

now_playing_bar::now_playing_bar(const page_tools& t, actions a) : m_tools(t), m_signs(std::move(a)), m_volume(t) { changed(change::live); }

void now_playing_bar::changed(change c) {
    if (c != change::live) return;
    if (m_tools.segno.live().elsewhere.empty()) consist_of({&m_signs, &m_volume}); // the volume is this computer's
    else consist_of({&m_signs});
}

void now_playing_bar::place(const rect& r) {
    part::place(r);
    m_signs.place(r);
    const auto l = lay_out_bar(r, {});
    m_volume.place(at(l.tools[static_cast<size_t>(tool::menu)].left - playing_volume_gap - player_volume, centre(r).y - 12, player_volume, 24));
}

void now_playing_bar::draw_words(painter& p, const paints& c) { draw_where_it_plays(p, c, m_tools.segno.live(), m_volume.area()); }

void now_playing_bar::signs::place(const rect& r) {
    part::place(r);
    const auto l = lay_out_bar(r, {});
    m_buttons[0].at = l.lead;
    m_buttons[1].at = l.tools[static_cast<size_t>(tool::menu)];
    m_buttons[2].at = l.tools[static_cast<size_t>(tool::show_queue)];
}

void now_playing_bar::signs::draw(painter& p, const paints& c) {
    constexpr wchar_t sign_down = 0xE70D, sign_menu = 0xE700, sign_queue = 0xE90D;
    const std::pair<wchar_t, float> all[] = {{sign_down, sign_back}, {sign_menu, sign}, {sign_queue, sign}};
    for (int i = 0; i < stops(); ++i) {
        draw_plate(p, c, i, false);
        p.icon(all[i].first, centre(m_buttons[i].at), all[i].second, i == 2 ? c.ink_quiet : c.ink_button);
    }
}

void now_playing_bar::signs::pressed(int index) { index == 0 ? what.close() : index == 1 ? what.menu() : what.show_queue(); }

} // namespace segno
