#include "ui/now_playing.h"

#include "look/measures.h"
#include "ui/album_view.h"
#include "ui/artist_view.h"
#include "ui/djs.h"
#include "ui/facts.h"
#include "ui/menus.h"
#include "ui/player_bar.h"
#include "ui/playing.h"
#include "ui/queue_lines.h"

#include <cmath>

namespace segno {

using namespace measure;

now_playing::now_playing(const page_tools& t, actions a)
    : m_tools(t), m_do(std::move(a)), m_close(m_do.close), m_cover(*this),
      m_artist(t, type::heading, [&t](const credit_part& to) { t.open(std::make_unique<artist_view>(t, to.artist_id, to.text)); }),
      m_album(t, type::row, [&t](const credit_part&) {
          if (const auto& now = t.segno.live().now)
              t.open(std::make_unique<album_view>(t, album{.id = now->album_id, .name = now->album, .artist_name = now->artist, .year = now->year, .cover = now->cover}));
      }),
      m_stars(t), m_list(t, {song_row, type::row, type::row_strong, type::facts, 32, 56, played_song, 36, playing_single}),
      m_transport(t, {.play = playing_play, .play_sign = 24, .sign = 20, .sign_quiet = 17, .button = button, .own_look = true}),
      m_output(t, m_do.play_on), m_bar_tools(t, tool::queues, m_do.use), m_wave(t, waveform::look::on_the_floor) {
    m_album.colour(links::ink::secondary);
    consist_of({&m_close, &m_cover, &m_artist, &m_album, &m_stars, &m_list, &m_transport, &m_output, &m_bar_tools, &m_wave});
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
    m_wave.changed(c);
    if (c == change::rating && m_stars.stops() && m_tools.segno.rated().id == m_tools.segno.live().now->album_id)
        m_stars.show(m_tools.segno.rated().id, m_tools.segno.rated().rating);
    if (c != change::live) return;
    const auto& now = m_tools.segno.live().now;
    m_transport.follow();
    m_output.changed(c);
    m_artist.show(now ? credit{{now->artist, now->artist_id}} : credit{});
    m_album.show(!now ? credit{} : now->year ? credit{{now->album, now->album_id}, {L" · " + std::to_wstring(now->year), {}}} : credit{{now->album, now->album_id}});
    const bool rated = now && album_plays(m_tools.segno.live());
    m_stars.show(rated ? now->album_id : "", rated ? now->album_rating : 0);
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
    const float w = width(r), high = height(r);
    const float wave = std::clamp(std::round(high * playing_wave_share), playing_wave_least, playing_wave_most), room = high - playing_top - playing_row - wave;
    const float gap = w < playing_narrow ? playing_gap_narrow : playing_gap, sides = 2 * playing_side;
    const float side = std::max(playing_cover_least, std::min({playing_cover_most, room, w - sides - gap - playing_words_least}));
    const float words = std::clamp(w - sides - gap - side, 0.f, playing_words_most);
    const float left = std::round((w - side - gap - words) / 2), top = r.top + playing_top + std::max(0.f, std::round((room - side) / 2)), x = left + side + gap, right = x + words;
    m_close.lay(at(r.left + bar_side, r.top + playing_top - button, button, button));
    m_cover.lay(at(left, top, side, side));

    const auto& now = m_tools.segno.live().now;
    const headline::sizes sizes = words < playing_low ? headline::sizes{40, 28, 24} : headline::sizes{52, 34, 30};
    m_title.fit(m_tools.paint, now ? now->title : L"Nothing plays", words, sizes);
    float y = top - m_title.rise();
    m_title_place = at(x, y, words, m_title.high());
    m_artist.lay(x, y += m_title.high(), words, playing_artist);
    m_album.lay(x, y += playing_artist + page_facts_gap, words - (m_stars.stops() ? stars::wide() + page_top : 0), playing_album);
    m_stars.place(at(right - stars::wide(), y, stars::wide(), playing_album));
    // It begins where a title on two lines leaves room for it, whatever this one needs: so it does not move from song to song.
    y = top + 2 * headline::line(sizes.two) + playing_artist + playing_album - page_facts_gap + playing_list_gap;
    m_list.place({x - plate_out, y, right + plate_out, std::max(y, top + side)});

    m_wave.place({r.left, r.bottom - wave, r.right, r.bottom});
    lay_row(r.bottom - wave - playing_row / 2, left, right);
    m_scroll.place(r, high);
}

// The times begin with the cover and the tools end with the list. The buttons stand in the middle of the panel, or as far left of it as the
// tools need, in a panel narrower than foobar2000's own window can be. The DJ's name shows when there is room for it.
void now_playing::lay_row(float middle, float left, float right) {
    const bool narrow = width(area()) < playing_narrow;
    const float apart = narrow ? playing_tool_narrow : playing_tool, end = right - sign / 2, free = playing_outer + button / 2 + flat_button_gap;
    const output::measures m{.volume = narrow ? playing_volume_narrow : playing_volume, .speaker = 26, .play_on = 26 + apart, .button = button};
    const auto output_left = [&](float words) { return end - 2 * apart - words - (narrow ? playing_volume_gap_narrow : playing_volume_gap) - m.volume - m.play_on - m.button / 2; };
    const bool named = !narrow && output_left(dj_words(m_tools)) >= centre(area()).x + free;
    const float tools = output_left(named ? dj_words(m_tools) : 0);
    m_bar_tools.lay_row(end, middle, apart, named);
    m_output.lay(tools + m.button / 2 + m.play_on + m.volume, middle, m);
    const float play = std::min(centre(area()).x, tools - free);
    m_transport.lay({play - free, middle - playing_row / 2, play + free, middle + playing_row / 2}, play, playing_inner, playing_outer);
    m_times = {left, middle - 10, play - free, middle + 10};
}

menu now_playing::menu_at(std::optional<point> at) {
    if (menu made = page::menu_at(at); !made.empty()) return made;
    const bool on_words = at && inside({m_title_place.left, m_title_place.top, m_title_place.right, m_album.area().bottom}, *at);
    return !at || inside(m_cover.area(), *at) || on_words ? playing_menu(m_tools) : menu{};
}

rect now_playing::shaded() const { return m_cover.area(); }

float now_playing::step(passed t) { return std::min(composite::step(t), until_next_second(m_tools.segno.live(), m_tools.segno.place())); }

void now_playing::draw_words(painter& p, const paints& c) {
    m_title.draw(p, {m_title_place.left, m_title_place.top}, c.ink);
    const auto& now = m_tools.segno.live().now;
    if (!now) return;
    const std::wstring gone = place_in_song(m_wave.shown_place());
    p.text(type::strong, gone, m_times, c.ink);
    p.text(type::body, L" / " + song_length(now->duration), {m_times.left + p.text_width(type::strong, gone), m_times.top, m_times.right, m_times.bottom}, c.ink_secondary);
}

void now_playing::large_cover::draw(painter& p, const paints& c) {
    const auto& now = of.m_tools.segno.live().now;
    cover.draw(p, c, area(), of.m_tools.covers, {now ? now->cover : cover_id{}});
    if (stop() == 0) draw_cover_focus(p, c, area());
}

void now_playing::close_button::draw(painter& p, const paints& c) {
    constexpr wchar_t sign_down = 0xE70D;
    draw_plate(p, c, 0, false);
    p.icon(sign_down, centre(area()), sign_back, c.ink_button);
}

} // namespace segno
