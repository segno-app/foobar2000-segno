#include "ui/album_view.h"

#include "look/measures.h"
#include "ui/artist_view.h"
#include "ui/facts.h"
#include "ui/menus.h"
#include "ui/playing.h"

#include <cmath>

namespace segno {

using namespace measure;

// ---- Details ----------------------------------------------------------------------------------------------------------

void details::show(const album& a) {
    m_facts.clear();
    m_genres.clear();
    const auto add = [&](const wchar_t* label, std::wstring value) {
        if (!value.empty()) m_facts.emplace_back(label, std::move(value));
    };
    const std::wstring heard = a.last_heard ? gone_by(a.last_heard, std::time(nullptr)) : L"";
    if (a.progress == progress::unfinished && a.resume) {
        std::wstring when = a.last_heard ? gone_by(a.last_heard, std::time(nullptr), true) : L"";
        if (when == L"now") when = L"just now";
        if (!when.empty()) when[0] = static_cast<wchar_t>(towupper(when[0]));
        add(L"Stopped", joined({when, a.resume->device}));
    }
    std::wstring genres;
    for (size_t i = 0; i < a.genres.size(); ++i) {
        genres += (i ? L", " : L"") + a.genres[i];
        if (i < 3) m_genres = genres;
    }
    add(L"Genres", genres);
    add(L"Edition", a.year != year_of(a) && a.year ? std::to_wstring(a.year) : L"");
    add(L"Added", a.created ? month(a.created) : L"");
    add(L"Label", a.label);
    add(L"Catalogue", a.catalogue);
    add(L"Format", a.format);
    add(L"Plays", a.play_count ? joined({std::to_wstring(a.play_count), heard.empty() ? L"" : L"last " + heard}) : L"");
}

float details::lay(float left, float top, float wide) {
    if (m_facts.empty()) {
        place({left, top, left, top});
        return 0;
    }
    m_buttons[0].at = at(left - 8, top, wide + 16, details_line);
    const float below = m_tools.memory.details_folded ? (m_genres.empty() ? 0 : details_row) : 8 + static_cast<float>(m_facts.size()) * (details_row + details_row_gap);
    place(at(left - 8, top, wide + 16, details_line + below));
    return details_line + below;
}

void details::draw(painter& p, const paints& c) {
    if (m_facts.empty()) return;
    constexpr wchar_t open = 0xE70E, closed = 0xE70D;
    const bool is_folded = m_tools.memory.details_folded;
    const rect& r = m_buttons[0].at;
    draw_plate(p, c, 0, false);
    const float left = r.left + 8, right = r.right - 8;
    p.text(type::strong, L"Details", {left, r.top, right, r.bottom}, c.ink);
    p.icon(is_folded ? closed : open, {right - 9, centre(r).y}, 10, c.ink_secondary);
    if (is_folded) return p.text(type::minor, m_genres, {left, r.bottom, right, r.bottom + details_row}, c.ink_secondary);
    float y = r.bottom + 8;
    for (const auto& [label, value] : m_facts) {
        p.text(type::facts, label, {left, y, left + details_label, y + details_row}, c.ink_faint);
        p.text(type::facts, value, {left + details_label, y, right, y + details_row}, c.ink);
        y += details_row + details_row_gap;
    }
}

void details::pressed(int) {
    auto memory = m_tools.memory;
    memory.details_folded = !memory.details_folded;
    m_tools.remember(memory);
    folded();
}

// ---- The page ---------------------------------------------------------------------------------------------------------

album_view::album_view(const page_tools& t, album known)
    : m_tools(t), m_album(std::move(known)), m_cover_place(t, 0, [this] { return dragged_album(m_album); }),
      m_artists(t, type::title, [&t](const credit_part& to) { t.open(std::make_unique<artist_view>(t, to.artist_id, to.text)); }), m_starts(*this), m_stars(t),
      m_list(t, {song_row, type::body, type::body, type::minor, 36, 60}, {.play = [this](const song_line& l) { m_tools.segno.play(service::album_id{m_album.id}, l.index); }, .menu_of = [this](size_t line) { return menu_of(line); },
          .drag_of = [this](size_t line) { return dragged_songs(m_list.songs_from(m_songs, line)); }}),
      m_details(t), m_trouble(t, [this] { load(); }) {
    m_details.folded = [this] { lay(); };
    show_album();
    load();
}

page_colour album_view::colour() const {
    if (!m_album.accent && !m_loaded && !m_failed) return {.kind = page_colour::loading};
    return {page_colour::own, m_album.cover, m_album.accent};
}

void album_view::load() {
    m_failed = false;
    m_tools.segno.album(m_album.id, alive(), m_tools.answers<album_page>(alive(), [this](answer<album_page> a) {
        if (a.value) {
            m_album = std::move(a.value->album);
            m_songs = std::move(a.value->songs);
            m_loaded = true;
            show_songs();
        } else if (a.gone || !m_loaded) {
            m_failed = true;
            m_trouble.failed(a.gone, L"this album");
        }
        show_album();
    }));
    show_album();
}

void album_view::changed(change c) {
    if (c == change::live) follow();
    if (c == change::library || (c == change::connection && m_failed)) load();
    if (c == change::rating && m_tools.segno.rated().id == m_album.id) {
        m_album.rating = m_tools.segno.rated().rating;
        m_stars.show(m_album.id, m_album.rating);
    }
}

void album_view::show_album() {
    m_artists.show(m_album.by.empty() ? credit{{m_album.artist_name, {}}} : m_album.by);
    m_stars.show(m_loaded ? m_album.id : std::string(), m_album.rating);
    if (m_loaded) m_details.show(m_album);
    if (m_failed) consist_of({&m_cover_place, &m_artists, &m_trouble});
    else consist_of({&m_cover_place, &m_artists, &m_starts, &m_stars, &m_list, &m_details});
    follow();
}

void album_view::show_songs() {
    std::vector<song_line> lines;
    int disc = 0;
    for (size_t i = 0; i < m_songs.size(); ++i) {
        const song& s = m_songs[i];
        if (m_album.discs.size() > 1 && s.disc != disc) {
            disc = s.disc;
            const auto of = std::ranges::find(m_album.discs, disc, &album::disc::number);
            lines.push_back({.of = song_line::kind::disc, .title = joined({L"Disc " + std::to_wstring(disc), of == m_album.discs.end() ? L"" : of->title})});
        }
        lines.push_back({.number = s.track ? std::to_wstring(s.track) : L"–", .title = s.title, .length = song_length(s.duration), .song_id = s.id, .index = i});
    }
    m_list.show(std::move(lines));
}

void album_view::follow() {
    const auto& l = m_tools.segno.live();
    std::optional<size_t> now;
    if (is_playing_album(l, m_album.id))
        for (size_t i = 0; i < m_songs.size(); ++i)
            if (m_songs[i].id == l.now->song_id) now = i;
    m_list.playing(now, playing_sign(l));
    m_starts.word = play_word(l, m_album.id, left_in(m_album));
    lay();
}

menu album_view::menu_of(size_t line) const {
    return song_menu(m_tools, m_list.songs_from(m_songs, line), [&s = m_tools.segno, id = m_album.id, index = m_list.lines()[line].index] { s.play(service::album_id{id}, index); }, false);
}

menu album_view::menu_at(std::optional<point> at) {
    if (menu made = page::menu_at(at); !made.empty() || m_failed) return made;
    const bool on_album = !at || inside(m_cover_place.area(), {at->x, at->y + m_scroll.y()}) || (at->y + m_scroll.y() < m_list.area().top && at->x > m_title.left);
    return on_album ? album_menu(m_tools, m_album) : menu{};
}

// ---- Places and drawing -----------------------------------------------------------------------------------------------

void album_view::place(const rect& r) {
    part::place(r);
    lay();
}

void album_view::lay() {
    const rect& r = area();
    if (width(r) <= 0) return;
    const float wide = width(r) - 2 * margin, side = std::min(page_cover_most, std::floor(wide * page_cover_share));
    const float left = r.left + margin, top = r.top + page_top, x = left + side + page_gap, right = r.right - margin;
    m_cover_place.place(at(left, top, side, side));
    float y = top - album_title_up;
    m_title = {x, y, right, y + album_title_line};
    m_artists.lay(x, y += album_title_line, right - x, page_artist_line);
    m_line = at(x, y += page_artist_line + page_facts_gap, right - x, 20);
    y += 20 + page_buttons_gap;
    if (m_failed) m_trouble.lay(x, y, right - x);
    m_starts.lay(x, y);
    m_stars.place(at(right - stars::wide(), y, stars::wide(), button));
    y += button + page_songs_gap;
    y += m_list.lay(x, y, right - x);
    const float below = top + side + details_gap;
    const float foot = std::max(y, below + m_details.lay(left, below, side));
    m_scroll.place({left, r.top, right, r.bottom}, foot + margin - r.top);
}

void album_view::draw_words(painter& p, const paints& c) {
    m_cover.draw(p, c, m_cover_place.area(), m_tools.covers, m_album.cover);
    p.text(type::album_title, m_album.name, m_title, c.ink);
    p.text(type::body, album_line(m_album), m_line, c.ink_secondary);
}

void album_view::starts::lay(float left, float top) {
    const auto& paint = of.m_tools.paint;
    const float play = word_button_side + 14 + word_button_gap + std::ceil(paint.text_width(type::strong, word)) + word_button_end;
    const float shuffle = 2 * flat_button_side + sign + word_button_gap + std::ceil(paint.text_width(type::body, L"Shuffle"));
    m_buttons[0].at = at(left, top, play, button);
    m_buttons[1].at = at(left + play + flat_button_gap, top, shuffle, button);
    place(at(left, top, play + flat_button_gap + shuffle, button));
}

void album_view::starts::draw(painter& p, const paints& c) {
    constexpr wchar_t play = 0xF5B0, pause = 0xF8AE, shuffle = 0xE8B1;
    const auto& l = of.m_tools.segno.live();
    const bool plays = is_playing_album(l, of.m_album.id) && l.state == live::state::playing;
    const rect& a = m_buttons[0].at;
    p.box(a, corner, c.accent);
    draw_pointed(p, 0, a, corner, c.plate_on);
    if (stop() == 0) p.edge(grown(a, 3), corner + 3, focus_line, c.ink);
    p.icon(plays ? pause : play, {a.left + word_button_side + 7, centre(a).y}, 14, c.on_accent);
    p.text(type::strong, word, {a.left + word_button_side + 14 + word_button_gap, a.top, a.right, a.bottom}, c.on_accent);
    const rect& b = m_buttons[1].at;
    draw_plate(p, c, 1, false);
    p.icon(shuffle, {b.left + flat_button_side + sign / 2, centre(b).y}, sign, c.ink_button);
    p.text(type::body, L"Shuffle", {b.left + flat_button_side + sign + word_button_gap, b.top, b.right, b.bottom}, c.ink_button);
}

void album_view::starts::pressed(int index) {
    auto& s = of.m_tools.segno;
    if (index == 0) play_or_go_on(s, of.m_album);
    else shuffle(s, service::album_id{of.m_album.id}, of.m_album.song_count);
}

} // namespace segno
