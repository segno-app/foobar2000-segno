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
    : m_tools(t), m_do(std::move(a)), m_change(now_playing_paints(standard_playing)), m_colours(ground_colours()), m_close(m_do.close), m_cover(*this),
      m_artist(t, type::heading, [&t](const credit_part& to) { t.open(std::make_unique<artist_view>(t, to.artist_id, to.text)); }),
      m_album(t, type::row, [&t](const credit_part&) {
          if (const auto& now = t.segno.live().now)
              t.open(std::make_unique<album_view>(t, album{.id = now->album_id, .name = now->album, .artist_name = now->artist, .year = now->year, .cover = now->cover}));
      }),
      m_stars(t),
      m_list(t, {.row = song_row, .title = type::row, .title_now = type::row_strong, .fine = type::facts, .number = playing_list_cover,
                 .length = playing_list_length, .cover = playing_list_cover, .single = playing_cover_row, .cover_gap = playing_list_gap_x,
                 .title_mark = true, .played_ink = true, .center_number = true}),
      m_transport(t, {.play = playing_play, .play_sign = 24, .sign = 20, .sign_quiet = 17, .button = button, .own_look = true}),
      m_output(t, m_do.play_on), m_bar_tools(t, tool::queues, m_do.use), m_wave(t, waveform::look::on_the_floor) {
    m_album.colour(links::ink::secondary);
    m_list.fade(false, playing_list_fade);
    m_list.on_play([this] { if (m_mouse) m_clicked = {*m_mouse, song_click}; });
    consist_of({&m_close, &m_cover, &m_artist, &m_album, &m_stars, &m_list, &m_transport, &m_output, &m_bar_tools, &m_wave});
    changed(change::live);
}

void now_playing::shown() { show_list(true); }

static std::optional<size_t> current_row(const live& l) {
    return l.current >= 0 && l.current < static_cast<int>(l.entries.size()) ? std::optional(static_cast<size_t>(l.current)) : std::nullopt;
}

void now_playing::show_list(bool other_music) {
    const auto& l = m_tools.segno.live();
    other_music |= std::exchange(m_shown, l.queue_id) != l.queue_id;
    auto lines = playing_lines(l);
    const auto& before = m_list.rows().lines();
    if (!before.empty() && !lines.empty() && before.front().index != lines.front().index && other_song())
        other_music = true; // bring the new group into view even after scrolling away
    m_list.show(std::move(lines), current_row(l), playing_sign(l), other_music);
}

void now_playing::changed(change c) {
    m_wave.changed(c);
    if (c == change::rating && m_stars.stops() && m_song && m_tools.segno.rated().id == m_song->album_id) { // the song that plays can be another by now
        m_stars.show(m_tools.segno.rated().id, m_tools.segno.rated().rating);
        if (!m_waits) m_change.newest().rating = m_stars.rating();
    }
    if (c != change::live) return;
    m_transport.follow();
    m_output.changed(c);
    m_full.to = m_tools.segno.live().now && m_tools.segno.live().state != live::state::playing ? 0.f : 1.f;
    show_list(false);
    if (!other_song()) {
        m_row = m_tools.segno.live().current; // the queue can have changed around it
        m_change.newest().row = current_row(m_tools.segno.live());
        m_waits.reset();
        show_song();
    } else if (m_still) {
        begin();
        m_change.finish();
    } else if (!m_waits) {
        m_waits = 0.f;
    }
    lay();
}

static std::wstring album_line(const live::playing& s) { return s.year ? s.album + L" · " + std::to_wstring(s.year) : s.album; }

void now_playing::show_song() {
    m_song = m_tools.segno.live().now;
    const bool rated = m_song && album_plays(m_tools.segno.live());
    m_artist.show(m_song ? credit{{m_song->artist, m_song->artist_id}} : credit{});
    m_album.show(!m_song ? credit{} : m_song->year ? credit{{m_song->album, m_song->album_id}, {L" · " + std::to_wstring(m_song->year), {}}} : credit{{m_song->album, m_song->album_id}});
    m_stars.show(rated ? m_song->album_id : "", rated ? m_song->album_rating : 0);
}

// ---- From one song to the next ----------------------------------------------------------------------------------------

bool now_playing::other_song() const {
    const auto& now = m_tools.segno.live().now;
    return now.has_value() != m_song.has_value() || (now && (now->song_id != m_song->song_id || now->cover != m_song->cover || now->title != m_song->title));
}

void now_playing::wear(const paints& c, bool known) {
    m_colours = c;
    m_known = known;
    if (!m_still && other_song()) return; // it takes them when it begins
    if (!m_still && m_late && known) { // the page has changed without them
        auto same = m_change.newest();
        same.colours = c;
        m_change.begin(std::move(same), centre(m_cover.area()), song_change::swing::none);
    } else m_change.newest().colours = c;
    m_late &= !known;
}

void now_playing::still(bool on) {
    m_still = on;
    if (!on) return;
    if (m_waits) begin(), lay();
    m_change.finish();
    m_full.jump(m_full.to);
}

void now_playing::begin() {
    const auto& l = m_tools.segno.live();
    auto from = song_change::swing::none;
    if (l.now && (!m_song || l.now->cover != m_song->cover)) {
        from = l.current < m_row ? song_change::swing::from_left : song_change::swing::from_right;
        m_cover.before = m_song ? std::optional(m_song->cover) : std::nullopt;
    }
    playing_look next;
    next.colours = m_colours;
    next.row = current_row(l);
    m_change.begin(std::move(next), m_clicked ? m_clicked->at : centre(m_cover.area()), from);
    m_late = !m_known;
    m_row = l.current;
    m_clicked.reset();
    m_waits.reset();
    show_song();
}

bool now_playing::press(point at, mouse_press c) {
    m_mouse = at;
    const bool taken = page::press(at, c);
    m_mouse.reset();
    return taken;
}

void now_playing::release(point at) {
    m_mouse = at;
    page::release(at);
    m_mouse.reset();
}

// What has the keyboard comes first: the stars, the volume and the waveform have a use of their own for the arrow keys.
bool now_playing::key(const key_press& k) {
    if (page::key(k)) return true;
    if (!k.plain()) return false;
    switch (k.code) {
    case VK_LEFT: m_wave.leap(-seek_step); return true;
    case VK_RIGHT: m_wave.leap(seek_step); return true;
    case 'N':
    case 'P':
        if (!k.again) m_transport.skip(k.code == 'N'); // held, it would go through song after song
        return true;
    default: return false;
    }
}

float now_playing::step(passed t) {
    if (m_clicked && (m_clicked->left -= t.seconds) <= 0) m_clicked.reset();
    float next = never;
    bool begun = false;
    if (m_waits) {
        *m_waits += t.seconds;
        if (begun = t.at_once || m_known || *m_waits >= song_wait; begun) begin(), lay();
        else next = song_wait - *m_waits;
    }
    if (!begun || t.at_once) m_change.step(t); // its time begins now
    m_wave.hold(m_waits.has_value());
    return std::min({next, next_step(m_full.step(t)), next_step(m_change.moves()), composite::step(t), until_next_second(m_tools.segno.live(), m_tools.segno.place())});
}

// ---- Places -----------------------------------------------------------------------------------------------------------
void now_playing::place(const rect& r) {
    if (width(r) != width(area()) || height(r) != height(area())) m_change.finish(); // what is left of older songs has no places here
    part::place(r);
    lay();
}

void now_playing::lay() {
    const rect& r = area();
    if (width(r) <= 0) return;
    const float w = width(r), high = height(r);
    const float wave = std::clamp(std::round((high - playing_wave_from) * playing_wave_share), playing_wave_least, playing_wave_most), room = high - playing_top - playing_row - wave;
    const float gap = w < playing_narrow ? playing_gap_narrow : playing_gap, sides = 2 * playing_side;
    const float side = std::max(playing_cover_least, std::min({playing_cover_most, room, w - sides - gap - playing_words_least}));
    const float words = std::clamp(w - sides - gap - side, 0.f, playing_words_most);
    const float left = std::round((w - side - gap - words) / 2), top = r.top + playing_top + std::max(0.f, std::round((room - side) / 2)), x = left + side + gap, right = x + words;
    m_close.lay(at(r.left + bar_side, r.top + playing_top - button, button, button));
    m_cover.lay(at(left, top, side, side));

    auto& look = m_change.newest();
    const headline::sizes sizes = words < playing_low ? headline::sizes{40, 28, 24} : headline::sizes{52, 34, 30};
    look.title.fit(m_tools.paint, m_song ? m_song->title : L"Nothing plays", words, sizes);
    float y = top - look.title.rise();
    look.title_place = at(x, y, words, look.title.high());
    m_artist.lay(x, y += look.title.high(), words, playing_artist);
    m_album.lay(x, y += playing_artist + page_facts_gap, words - (m_stars.stops() ? stars::wide() + page_top : 0), playing_album);
    m_stars.place(at(right - stars::wide(), y, stars::wide(), playing_album));
    look.artist = m_song ? m_song->artist : L"";
    look.album = m_song ? album_line(*m_song) : L"";
    look.artist_place = {x, m_artist.area().top, right, m_artist.area().bottom};
    look.album_place = {x, y, right - (m_stars.stops() ? stars::wide() + page_top : 0), y + playing_album};
    look.stars_place = m_stars.area();
    look.rating = m_stars.stops() ? m_stars.rating() : -1;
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
    const rect& title = m_change.newest().title_place;
    const bool on_words = at && inside({title.left, title.top, title.right, m_album.area().bottom}, *at);
    return !at || inside(m_cover.area(), *at) || on_words ? playing_menu(m_tools) : menu{};
}

// ---- Drawing ----------------------------------------------------------------------------------------------------------

static rect posed(const rect& r, const cover_pose& at, float full) {
    const point m = centre(r);
    const float x = m.x + at.aside * width(r), half = width(r) / 2 * at.scale * std::lerp(playing_paused, 1.f, full);
    return {x - half, m.y - half, x + half, m.y + half};
}

std::optional<shown_cover> now_playing::large() const {
    const rect at = posed(m_cover.area(), {}, m_full.x);
    const float side = width(at);
    return shown_cover{{m_song ? m_song->cover : cover_id{}}, at, m_cover.leans(), {playing_shade_down * side, playing_shade_soft * side, true}};
}

rect now_playing::shaded() const { return cover_stands() && !away() ? m_cover.area() : rect{}; }
bool now_playing::away() const { return m_tools.covers.left_out(large()->at, large()->face); }

void now_playing::draw(painter& p, const paints& c) {
    const auto& circles = m_change.circles();
    const paints& last = circles.empty() ? c : circles.back().to.colours;
    m_cover.prepare(p, last);
    draw_look(p, m_change.under(), circles.empty());
    for (const auto& one : circles) {
        const painter::within_circle within(p, one.from, one.radius(area()));
        p.stand_on(one.to.colours.ground);
        p.ground(area());
        draw_look(p, one.to, &one == &circles.back());
    }
    m_cover.draw(p, last);
}

// The parts are what they are now in every look; only the words of a song that is over are drawn from what is left of it.
void now_playing::draw_look(painter& p, const playing_look& look, bool newest) {
    const paints& c = look.colours;
    m_list.draw_with(p, c, look.row); // first: its ends lie under the plain ground, which would cut the shadow
    m_cover.draw_shades(p);
    look.title.draw(p, {look.title_place.left, look.title_place.top}, c.ink);
    if (const auto& now = m_tools.segno.live().now) {
        const std::wstring gone = place_in_song(m_wave.shown_place());
        p.text(type::strong, gone, m_times, c.ink);
        p.text(type::body, L" / " + song_length(now->duration), {m_times.left + p.text_width(type::strong, gone), m_times.top, m_times.right, m_times.bottom}, c.ink_secondary);
    }
    if (!newest) {
        p.text(type::heading, look.artist, look.artist_place, c.accent_text);
        p.text(type::row, look.album, look.album_place, c.ink_secondary);
        if (look.rating >= 0) stars::draw_rating(p, c, look.stars_place, look.rating);
    }
    for (part* const one : parts())
        if (one != &m_cover && one != &m_list && (newest || (one != &m_artist && one != &m_album && one != &m_stars))) one->draw(p, c);
}

void now_playing::large_cover::prepare(painter& p, const paints& c) {
    auto& covers = of.m_tools.covers;
    const float side = width(area());
    if (!of.m_change.moves()) {
        before.reset();
        if (const auto* const next = next_in(of.m_tools.segno.live()); next && next->song) covers.find(next->song->cover, side); // it is here when it is needed
    }
    if (of.cover_stands()) return;
    const cover_id now = of.m_song ? of.m_song->cover : cover_id{};
    sheet.make(p, c, side, covers.find(now, side).bits, now.generated);
    if (before) sheet_before.make(p, c, side, covers.find(*before, side).bits, before->generated);
}

void now_playing::large_cover::draw_shades(painter& p) const {
    if (of.cover_stands() || of.away()) return; // it is in the ground
    const auto one = [&](const cover_sheet& s, const cover_pose& pose, tilt by) {
        const painter::moved strength(p, pose.strength, 0, 0);
        s.draw_shade(p, posed(area(), pose, of.m_full.x), {pose.turn + by.across, by.down});
    };
    if (before) one(sheet_before, of.m_change.leaving(), {});
    one(sheet, of.m_change.coming(), m_lean.now());
}

void now_playing::large_cover::draw(painter& p, const paints& c) {
    if (of.away()) return;
    if (!of.cover_stands()) {
        const auto one = [&](const cover_sheet& s, const cover_pose& pose, tilt by) {
            const painter::moved strength(p, pose.strength, 0, 0);
            s.draw(p, posed(area(), pose, of.m_full.x), {pose.turn + by.across, by.down});
        };
        if (before) one(sheet_before, of.m_change.leaving(), {});
        one(sheet, of.m_change.coming(), m_lean.now());
    } else cover.draw(p, c, area(), of.m_tools.covers, {of.m_song ? of.m_song->cover : cover_id{}});
    if (stop() == 0) draw_cover_focus(p, c, area());
}
void now_playing::close_button::draw(painter& p, const paints& c) {
    constexpr wchar_t sign_down = 0xE70D;
    draw_plate(p, c, 0, false);
    p.icon(sign_down, centre(area()), sign_back, c.ink_button);
}

} // namespace segno
