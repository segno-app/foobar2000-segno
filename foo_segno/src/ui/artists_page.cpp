#include "ui/artists_page.h"

#include "look/measures.h"
#include "ui/artist_view.h"
#include "ui/facts.h"
#include "ui/menus.h"

#include <cmath>

namespace segno {

using namespace measure;

constexpr int recent_most = 24; // some pages of the shelf
constexpr const wchar_t* all_artists = L"All artists";

static tile tile_of(const artist& a) {
    return {.cover = a.cover, .name = a.name, .line = count_of(a.album_count, L"album"), .other_id = a.id, .round = true};
}

artists_page::artists_page(const page_tools& t)
    : m_tools(t),
      m_recent(t, L"Recently played", {.of = tiles::look::kind::circles, .gap = artist_apart, .most = artist_circle, .words = 1, .rows = 1}, actions_of(m_played.artists)),
      m_filter(t, {.entered = [this] { focus_list(); },
                   .escaped = [this] {
                       if (!m_filter.text().empty()) m_filter.text(L""), show();
                   },
                   .clicked = [this] { focus_filter(); },
                   .changed = [this] { show(); },
                   .key = [this](const key_press& k) {
                       if (k.code == VK_DOWN && k.plain() && !m_shown.empty()) return m_tools.box->post(alive(), [this] { focus_list(); }), true;
                       return false;
                   }}),
      m_covers(t, {.of = tiles::look::kind::list, .name = all_artists}, actions_of(m_shown)),
      m_trouble(t, [this] { load(); }) {
    load();
}

void artists_page::filter_box::draw(painter& p, const paints& c) {
    const rect& r = area();
    if (width(r) <= 0) return;
    const bool on = here();
    p.box(r, corner, c.field);
    p.edge(r, corner, 1, c.field_edge);
    const float line = on ? 2.f : 1.f;
    p.box({r.left + 1, r.bottom - line, r.right - 1, r.bottom}, 0, on ? c.ink : c.field_line);
    take_colours(c);
}

void artists_page::active(bool on) {
    m_active = on;
    if (!on || m_named.artists.empty()) return m_filter.close();
    if (m_tools.window && !m_filter.is_open()) m_tools.box->post(alive(), [this] { if (m_active && !m_named.artists.empty()) m_filter.open(), lay(); });
}

void artists_page::filter(const std::wstring& words) {
    m_filter.text(words);
    show();
}

void artists_page::focus_filter() {
    if (!m_active || !m_tools.focus_stop) return;
    int stop = 0;
    for (part* const one : parts()) {
        if (one == &m_filter) return m_tools.focus_stop(*this, stop);
        stop += one->stops();
    }
}

void artists_page::focus_list() {
    if (!m_active || !m_tools.focus_stop || m_shown.empty()) return;
    int stop = 0;
    for (part* const one : parts()) {
        if (one == &m_covers) return m_tools.focus_stop(*this, stop);
        stop += one->stops();
    }
}

tiles::actions artists_page::actions_of(const std::vector<artist>& these) {
    return {.open = [this, &these](size_t i) { m_tools.open(std::make_unique<artist_view>(m_tools, these[i].id, these[i].name, these[i].cover)); },
        .menu_of = [this, &these](size_t i) { return artist_menu(m_tools, these[i]); }, .drag_of = [&these](size_t i) { return dragged_artist(these[i]); }};
}

void artists_page::load() {
    const auto into = [this](answered& got) {
        return m_tools.answers<std::vector<artist>>(alive(), [this, &got](answer<std::vector<artist>> a) {
            if (a.value) got = {.artists = std::move(*a.value), .here = true, .whole = !a.beginning};
            else if (got.whole) got.failed = true;
            else got = {.failed = true}; // the beginning alone would look like all of them
            show();
        });
    };
    m_tools.segno.recent_artists(recent_most, alive(), into(m_played));
    m_tools.segno.artists(alive(), into(m_named));
}

void artists_page::show() {
    // Both at once, so that the shelf pushes nothing down.
    if (!(m_played.here || m_played.failed) || !(m_named.here || m_named.failed)) return;
    const std::wstring trimmed = without_ends(m_filter.text());
    const std::wstring needle = fold_letters(trimmed);
    if (std::exchange(m_needle, needle) != needle) m_scroll.jump(0);
    const bool filtering = !m_needle.empty();

    std::vector<tile> played, named;
    std::vector<heading> letters;
    m_shown.clear();
    for (const artist& one : m_played.artists) played.push_back(tile_of(one));
    for (const artist& one : m_named.artists) {
        if (filtering && fold_letters(one.name).find(needle) == std::wstring::npos) continue;
        if (letters.empty() || letters.back().text != one.letter) letters.push_back({named.size(), one.letter});
        named.push_back(tile_of(one));
        m_shown.push_back(one);
    }
    m_recent.covers().show(std::move(played));
    m_covers.show(std::move(named), std::move(letters));
    if (!m_named.here) m_trouble.failed(false, L"your artists");
    else if (m_named.artists.empty() && m_named.whole) m_trouble.say(L"No artists yet.");
    else if (filtering && m_shown.empty() && m_named.whole) m_trouble.say(L"No results for \x201C" + trimmed + L"\x201D");

    if (m_named.artists.empty()) {
        m_filter.close();
        consist_of({&m_trouble});
    } else if (filtering && m_shown.empty()) {
        if (m_named.whole) consist_of({&m_filter, &m_trouble});
        else consist_of({&m_filter});
    } else if (filtering) {
        consist_of({&m_filter, &m_covers});
    } else {
        consist_of({&m_recent, &m_filter, &m_covers});
    }
    active(m_active);
    lay();
}

void artists_page::changed(change c) {
    if (c == change::library || (c == change::connection && (m_played.failed || m_named.failed))) load();
}

void artists_page::place(const rect& r) {
    part::place(r);
    lay();
}

void artists_page::lay() {
    const rect& r = area();
    if (width(r) <= 0) return;
    const float left = r.left + margin, wide = width(r) - 2 * margin;
    float y = r.top + page_top;
    if (m_named.artists.empty()) {
        m_filter_at = {};
        m_filter.show({}, 0, r);
        m_trouble.lay(left, y, wide);
        m_scroll.place({left, r.top, left + wide, r.bottom}, height(r));
        return;
    }
    const bool filtering = !m_needle.empty();
    if (!filtering)
        if (const float high = m_recent.lay(left, y, wide); high > 0) y += high + shelf_gap;
    m_head = {left, y, left + wide, y + artists_head};
    const float fw = std::min(artists_filter_width, std::max(0.f, wide - 180));
    m_filter_at = fw > 0 ? at(left + wide - fw, y + (artists_head - artists_filter_height) / 2, fw, artists_filter_height) : rect{};
    y = m_head.bottom + letter_above;
    if (filtering && m_shown.empty()) {
        m_trouble.lay(left, y, wide);
        m_scroll.place({left, r.top, left + wide, r.bottom}, y + 60 - r.top);
    } else {
        m_scroll.place({left, r.top, left + wide, r.bottom}, y + m_covers.lay(left, y, wide) + margin - r.top);
    }
    m_filter.show(m_filter_at, m_scroll.y(), r);
}

float artists_page::step(passed t) {
    const float next = page::step(t);
    if (!m_named.artists.empty()) m_filter.show(m_filter_at, m_scroll.y(), area());
    return next;
}

void artists_page::draw_words(painter& p, const paints& c) {
    if (m_named.artists.empty()) return;
    p.text(type::shelf_title, all_artists, m_head, c.ink);
    if (!m_named.whole) return; // how many there are is not known yet
    const float wide = std::ceil(p.text_width(type::shelf_title, all_artists));
    const float right = width(m_filter_at) > 0 ? m_filter_at.left - release_count_gap : m_head.right;
    p.text(type::body, number_of(static_cast<int>(m_shown.size())), {m_head.left + wide + release_count_gap, m_head.top, right, m_head.bottom}, c.ink_secondary);
}

} // namespace segno
