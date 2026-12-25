#include "ui/marked_cover.h"

#include "draw/cover.h"
#include "ui/facts.h"

#include <cmath>
#include <utility>

namespace segno {

using namespace measure;

marked_cover cover_of(const live& l, const album& a, bool with_rating) {
    return {.face = {a.cover}, .now = is_playing_album(l, a.id), .rating = with_rating ? a.rating : 0, .heard = a.progress == progress::unfinished ? a.heard : 0, .left_in = left_in(a)};
}
marked_cover cover_of(const live& l, const artist& a) { return {.face = face_of(a), .now = is_playing_artist(l, a.id), .plays = false}; }

bool is_marked(float side) { return side >= cover_marked; }

std::wstring play_word(const live& l, const marked_cover& of) {
    if (of.now) return word_of_live(l);
    return of.left_in ? L"Resume song " + std::to_wstring(of.left_in) : L"Play";
}

std::wstring words_of_marks(const live& l, const marked_cover& of) {
    const std::wstring heard = of.heard >= heard_least ? L"Unfinished, " + std::to_wstring(std::lround(of.heard * 100)) + L" %" : L"";
    return joined({of.now ? playing_words(l) : heard, of.rating ? count_of(of.rating, L"star") : L""});
}

static bool plays_now(const live& l, const marked_cover& of) { return of.now && l.state == live::state::playing; }
// While it plays, ▶ would do nothing.
static bool has_play(const live& l, const marked_cover& of) { return of.plays && (of.pauses || !plays_now(l, of)); }

rect cover_hover::play_place(const rect& cover) const {
    if (!is_marked(width(cover))) return cover;
    const bool large = width(cover) >= cover_large;
    const float edge = large ? mark_edge_large : mark_edge, across = large ? play_on_cover_large : play_on_cover;
    return at(cover.left + edge, cover.bottom - edge - across, across, across);
}

// ---- The mouse --------------------------------------------------------------------------------------------------------

cover_hover::target cover_hover::find(const live& l, const marked_cover& of, int index, const rect& cover, point at) const {
    return {index, has_play(l, of) && coming(index) > 0 && inside(play_place(cover), at)};
}

void cover_hover::hover(target now) {
    if (now.index != m_pointed.index) {
        m_rested = 0;
        m_play.jump(0);
    }
    m_pointed = now;
}

float cover_hover::step(passed t) {
    if (m_in_rows) { // with the picture that comes now; the next one knows whether the mouse is on it
        const bool comes = m_pointed.index >= 0 && m_play.x < 1;
        return m_play.jump(1), next_step(comes);
    }
    float next = never;
    if (m_pointed.index >= 0 && m_rested < hover_rest) {
        m_rested += t.seconds;
        next = std::max(0.f, hover_rest - m_rested);
        if (next == 0) m_play.to = 1;
    }
    return std::min(next, next_step(m_play.step(t)));
}

hint cover_hover::tip(const live& l, const marked_cover& of, const rect& cover) const {
    return m_pointed.on_play && has_play(l, of) ? hint{play_word(l, of), play_place(cover)} : hint{};
}

bool cover_hover::press(target at, bool twice) {
    if (twice && m_played) return false;
    m_played = at.on_play;
    return true;
}

// ---- Drawing ----------------------------------------------------------------------------------------------------------

// On its dark plate. Signs that are wider than high need more room, and the speaker without waves stands at the left of its own.
static void draw_playing(painter& p, const paints& c, const live& l, point middle, bool large) {
    const wchar_t sign_of = playing_sign(l);
    const auto device = device_of(l);
    const auto kind = device ? device->kind : device_kind::phone;
    const float more = !device ? 0.f : kind == device_kind::laptop ? 2.f : kind == device_kind::tablet || kind == device_kind::desktop || kind == device_kind::car ? 1.f : 0.f;
    const float size = (large ? 12.f : 10.f) + more;
    if (!device && l.state != live::state::playing) middle.x += std::round(size * 0.3125f);
    p.icon(sign_of, middle, size, c.mark_ink);
}

void cover_hover::draw(painter& p, const paints& c, const rect& r, pictures& covers, const live& l, const marked_cover& of, int index) const {
    if (!draw_picture(p, c, r, covers, of.face)) return;
    const float marks = covers.marks_seen(r, of.face);
    const float play_seen = has_play(l, of) ? coming(index) * marks : 0;
    if (marks > 0 && is_marked(width(r)) && !of.face.round) {
        const painter::moved coming(p, marks, 0, 0);
        const bool large = width(r) >= cover_large;
        const float edge = large ? mark_edge_large : mark_edge, across = large ? mark_large : mark;
        if (of.rating) {
            const rect box = at(r.right - edge - across, r.top + edge, across, across);
            const float round = large ? 5.6f : 4.5f;
            p.box(box, round, c.mark);
            p.edge(box, round, p.hairline(), c.mark_track);
            p.text(large ? type::mark_large : type::mark, std::to_wstring(of.rating), box, c.mark_ink, side::middle);
        }
        // One at a time: ▶ before playing, playing before unfinished.
        if (play_seen < 1 && (of.now || of.heard >= heard_least)) {
            const point m{r.left + edge + across / 2, r.bottom - edge - across / 2};
            p.disc(m, across / 2, c.mark);
            p.ring(m, across / 2 - p.hairline() / 2, p.hairline(), 1, c.mark_track);
            if (of.now) draw_playing(p, c, l, m, large);
            else draw_ring(p, m, large ? 14.f : 12.f, 2.5f, of.heard, c.mark_ink, c.mark_track);
        }
    }
    if (play_seen <= 0) return;
    const painter::moved fade(p, play_seen, 0, 0);
    draw_play(p, c, r, l, of);
}

void draw_play_sign(painter& p, point middle, float high, bool pause, const colour& c) {
    constexpr wchar_t sign_play = 0xF5B0, sign_pause = 0xF8AE;
    // The triangle fills 88 % of its box and stands a little right in it; it belongs 7 % of its height right of the middle.
    if (!pause) middle.x += high * 0.036f;
    p.icon(pause ? sign_pause : sign_play, middle, high / 0.88f, c);
}

void cover_hover::draw_play(painter& p, const paints& c, const rect& r, const live& l, const marked_cover& of) const {
    const float side = width(r);
    const bool whole = !is_marked(side), large = side >= (whole ? 48 : cover_large);
    const rect box = play_place(r);
    const point m = centre(box);
    if (whole) {
        p.box(box, cover_corner(side), c.cover_dim);
    } else {
        p.disc(m, width(box) / 2, m_pointed.on_play ? c.play_pointed : c.play);
        p.ring(m, width(box) / 2 - p.hairline() / 2, p.hairline(), 1, c.mark_track);
    }
    // Exactly when it resumes, and never empty nor closed.
    if (of.left_in && !of.now) draw_ring(p, m, large ? 30.f : 24.f, large ? 2.5f : 2.f, std::clamp(of.heard, 0.05f, 0.95f), c.mark_ink, c.play_track);
    const float sign_high = whole ? std::max(11.f, side * 0.28f) : large ? 14.f : 11.f;
    draw_play_sign(p, m, sign_high, plays_now(l, of), c.mark_ink);
}

void draw_name(painter& p, const paints& c, const live& l, type t, const std::wstring& name, const rect& r, bool now, const colour& ink, side at) {
    if (!now) return p.text(t, name, r, ink, at);
    const float sign_room = row_sign + row_sign_gap;
    float left = r.left;
    if (at == side::middle) left += std::max(0.f, (width(r) - sign_room - std::ceil(p.text_width(t, name))) / 2);
    p.icon(playing_sign(l), {left + row_sign / 2, centre(r).y}, row_sign, playing_ink(l, c));
    p.text(t, name, {left + sign_room, r.top, r.right, r.bottom}, ink);
}

} // namespace segno
