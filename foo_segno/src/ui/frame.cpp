#include "ui/frame.h"

#include "look/measures.h"

#include <cmath>

namespace segno {
namespace {

std::unique_ptr<page> make_page(section s) {
    switch (s) {
    case section::home: return std::make_unique<title_page>(L"Home");
    case section::artists: return std::make_unique<title_page>(L"Artists");
    default: return std::make_unique<title_page>(L"Albums");
    }
}

} // namespace

frame::frame(painter& p, std::shared_ptr<post_box> box, frame_memory memory, std::function<void(const frame_memory&)> remember, bool signed_in)
    : root(p), m_remember(std::move(remember)), m_memory(memory), m_signed_in(signed_in),
      m_page_colours(page_paints(standard_album)), m_playing_colours(now_playing_paints(standard_now_playing)),
      m_tools{p, m_covers, std::move(box), [this](std::unique_ptr<page> next) { open(std::move(next)); }},
      m_pages(make_page(section::home), section::home),
      m_top_bar(p, {.back = [this] { go(-1); }, .open = [this](section s) { open(s); }, .toggle_queue = [this] { show_queue(!m_memory.queue_open); }}),
      m_playing_bar({.close = [this] { show_now_playing(false); }, .show_queue = [this] { show_now_playing(false), show_queue(true); }}),
      m_player_bar([this] { show_now_playing(true); }),
      m_edge({.move = [this](float wider_by) { drag_queue(wider_by); }, .begin = [this] { m_drag_width = m_queue_width; },
          .finish = [this] { m_remember(m_memory); }, .reset = [this] { m_drag_width = 0, drag_queue(0), m_remember(m_memory); }}) {
    m_queue_way.jump(memory.queue_open ? 1.f : 0.f);
    take_up();
}

void frame::take_page_colours() {
    const album_colours now = m_pages.top().colours();
    if (now == m_album) return;
    m_album = now;
    m_page_colours.go(page_paints(now));
}

void frame::windows_colours_changed() {
    m_page_colours.go(page_paints(m_album));
    m_playing_colours.go(now_playing_paints(standard_now_playing));
}

caption_colours frame::caption() const {
    return caption_of((m_playing_way.x > 0.5f ? m_playing_colours : m_page_colours).to());
}

// ---- What is shown ----------------------------------------------------------------------------------------------------

part& frame::front_page() { return !m_signed_in ? m_sign_in : m_playing ? static_cast<part&>(m_now_playing) : m_pages.top(); }

std::vector<part*> frame::parts() {
    if (!m_signed_in) return {&m_sign_in};
    if (m_playing) return {&m_playing_bar, &m_now_playing};
    if (!m_memory.queue_open) return {&m_top_bar, &m_pages.top(), &m_player_bar};
    return {&m_top_bar, &m_pages.top(), &m_edge, &m_queue, &m_player_bar};
}

part* frame::find(point at) {
    // The queue's edge lies over what is at both sides of it.
    return m_signed_in && !m_playing && m_memory.queue_open && inside(m_edge.area(), at) ? &m_edge : root::find(at);
}

void frame::take_up() {
    m_top_bar.show(m_pages.from(), m_pages.can_go(-1), m_memory.queue_open);
    arrange();
    root::take_up(front_page());
}

void frame::come_from(float side) {
    m_page_side = side;
    m_page_way.jump(0);
    m_page_way.to = 1;
}

void frame::open(section s) {
    if (s == m_pages.from() && m_pages.at_section()) return;
    let_go();
    m_pages.open(make_page(s), s);
    come_from(1);
    take_up();
}

void frame::open(std::unique_ptr<page> p) {
    show_now_playing(false);
    let_go();
    m_pages.open(std::move(p));
    come_from(1);
    take_up();
}

bool frame::close_over_page() {
    if (m_playing) show_now_playing(false);
    else if (m_queue_over && m_memory.queue_open) show_queue(false);
    else return false;
    return true;
}

void frame::go(int by) {
    if (!m_signed_in || (by < 0 && close_over_page()) || m_playing || !m_pages.can_go(by)) return;
    let_go();
    m_pages.go(by);
    come_from(static_cast<float>(by));
    take_up();
}

void frame::show_now_playing(bool on) {
    if (on == m_playing || !m_signed_in) return;
    let_go();
    m_playing = on;
    m_playing_way.to = on ? 1.f : 0.f;
    take_up();
}

void frame::show_queue(bool on) {
    if (on == m_memory.queue_open || !m_signed_in) return;
    let_go();
    m_memory.queue_open = on;
    m_queue_way.to = on ? 1.f : 0.f;
    m_remember(m_memory);
    take_up();
}

void frame::drag_queue(float wider_by) {
    // Kept as it is shown, so that a drag past the end does not have to come back all the way.
    m_memory.queue_width = m_drag_width > 0 ? queue_width(m_drag_width + wider_by, m_w) : 0;
    arrange();
}

// ---- Places and time --------------------------------------------------------------------------------------------------

void frame::resize(float w, float h) {
    m_w = w;
    m_h = h;
    arrange();
}

void frame::arrange() {
    m_queue_width = queue_width(m_memory.queue_width, m_w);
    const frame_layout l = lay_out(m_w, m_h, m_queue_width, m_queue_way.x);
    m_queue_over = l.queue_over;
    m_top_bar.place(l.top_bar);
    m_playing_bar.place(l.top_bar);
    m_pages.top().place(l.page);
    m_queue.lie_over_page(l.queue_over);
    m_queue.place(l.queue);
    m_edge.place(l.queue_edge);
    m_player_bar.place(l.player_bar);
    m_now_playing.place(l.overlay);
    m_sign_in.place(l.overlay);
}

float frame::step(passed t) {
    take_page_colours();
    bool moving = m_page_colours.step(t);
    moving |= m_playing_colours.step(t);
    moving |= m_page_way.step(t);
    moving |= m_playing_way.step(t);
    if (const float was = m_queue_way.x; m_queue_way.step(t) || m_queue_way.x != was) {
        moving = true;
        arrange();
    }
    // Also what is just being covered: its movements end too.
    return std::min(next_step(moving), step_parts(t, {&m_top_bar, &m_pages.top(), &m_edge, &m_queue, &m_player_bar, &m_playing_bar, &m_now_playing, &m_sign_in}));
}

// ---- Keyboard ---------------------------------------------------------------------------------------------------------

bool frame::key(const key_press& k) {
    if (root::key(k)) return true;
    if (k.code == VK_ESCAPE && k.plain()) return close_over_page();
    return front_page().key(k); // scrolling keys, wherever the keyboard is
}

bool frame::command(const key_press& k) {
    const bool alt = k.alt && !k.ctrl && !k.shift, ctrl_alt = k.ctrl && k.alt && !k.shift;
    if (alt && k.code == VK_LEFT) go(-1);
    else if (alt && k.code == VK_RIGHT) go(1);
    else if (ctrl_alt && k.code == 'Q') m_playing ? (show_now_playing(false), show_queue(true)) : show_queue(!m_memory.queue_open);
    else if (ctrl_alt && k.code == 'N') show_now_playing(!m_playing);
    else return false;
    return true;
}

// ---- Drawing ----------------------------------------------------------------------------------------------------------

void frame::draw() {
    if (m_playing_way.x < 1) draw_pages();
    if (m_playing_way.x > 0) draw_now_playing();
    else m_playing_ground = {}; // a picture of the whole panel is not kept for nothing
}

void frame::draw_pages() {
    auto& p = m_painter;
    const paints& c = m_page_colours.now();
    m_page_ground.lay(p, c, m_w, m_h);
    p.ground({0, 0, m_w, m_h});
    if (!m_signed_in) return m_sign_in.draw(p, c);
    {
        const painter::moved coming(p, m_page_way.x, m_page_side * measure::page_shift * (1 - m_page_way.x), 0);
        m_pages.top().draw(p, c);
    }
    if (m_queue_way.x > 0) m_queue.draw(p, c);
    if (m_memory.queue_open) m_edge.draw(p, c);
    m_top_bar.draw(p, c);
    m_player_bar.draw(p, c);
}

// Its ground grows from the cover in the player bar. Cut by a circle's own shape: a layer as large as the window costs more.
void frame::draw_now_playing() {
    auto& p = m_painter;
    const paints& c = m_playing_colours.now();
    m_playing_ground.lay(p, c, m_w, m_h);
    const float t = m_playing_way.x;
    if (t < 1) {
        const point from = m_player_bar.cover();
        p.ground_circle(from, t * std::hypot(std::max(from.x, m_w - from.x), std::max(from.y, m_h - from.y)));
    } else p.ground({0, 0, m_w, m_h});
    // Its words come when the ground has reached them.
    const painter::moved coming(p, std::clamp(2 * t - 1, 0.f, 1.f), 0, 0);
    m_playing_bar.draw(p, c);
    m_now_playing.draw(p, c);
}

} // namespace segno
