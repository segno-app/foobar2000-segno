#include "ui/frame.h"

#include "look/cover_colours.h"
#include "look/measures.h"
#include "ui/albums_page.h"
#include "ui/artists_page.h"
#include "ui/facts.h"
#include "ui/home_page.h"
#include "ui/menus.h"
#include "ui/playlist_view.h"
#include "ui/queues.h"

#include <cmath>

namespace segno {
namespace {

std::unique_ptr<page> make_page(const page_tools& t, section s) {
    switch (s) {
    case section::home: return std::make_unique<home_page>(t);
    case section::artists: return std::make_unique<artists_page>(t);
    default: return std::make_unique<albums_page>(t);
    }
}

} // namespace

frame::frame(painter& p, service& s, std::shared_ptr<post_box> box, frame_host host)
    : root(p), m_host(std::move(host)), m_signed_in(s.connection() != connection::signed_out),
      m_page_colours(neutral_paints(m_host.light())), m_covers(p, s, box),
      m_tools{p, m_covers, s, std::move(box), m_host.window, m_host.memory,
          [this](const frame_memory& now) { m_host.memory = now, m_host.remember(m_host.memory); }, [this](std::unique_ptr<page> next) { open(std::move(next)); }, [this](dragged what) { carry(std::move(what)); },
          [this](question q) { ask(std::move(q)); }, [this](menu m, rect at) { show_menu(std::move(m), at, opens::by_left); },
          [this](const std::string& id) { forget_playlist(id); }, [this](bool dislike) { leave_album(dislike); }, m_leaving, m_alive, m_host.by_year},
      m_pages(make_page(m_tools, section::home), section::home),
      m_now_playing(m_tools, {.close = [this] { show_now_playing(false); }, .play_on = [this](const rect& at) { open_play_on(at); }, .use = [this](tool which, const rect& at) { use(which, at); }}), m_sign_in(m_tools, [this] { open_menu(lay_out_bar({0, 0, m_w, measure::bar}, {}).tools.back()); },
          [this](int stop) { set_focus(&m_sign_in, stop); }),
      m_top_bar(p, {.back = [this] { go(-1); }, .open = [this](section s) { open(s); }}),
      m_search(m_tools, {.entered = [this] { if (results()) results()->open_best(); }, .escaped = [this] { leave_search(); }, .clicked = [this] { set_focus(&m_search, 0); },
                            .changed = [this] { searched(); }, .key = [this](const key_press& k) { return search_key(k); }}),
      m_bar_tools(m_tools, tool::show_queue, [this](tool which, const rect& at) { use(which, at); }),
      m_player_bar(m_tools, [this] { show_now_playing(true); }, [this](const rect& at) { open_play_on(at); }),
      m_queue(m_tools, [this](const rect& at) { open_djs(at); }),
      m_edge({.move = [this](float wider_by) { drag_queue(wider_by); }, .begin = [this] { m_drag_width = m_queue_width; },
          .finish = [this] { m_host.remember(m_host.memory); }, .reset = [this] { m_drag_width = 0, drag_queue(0), m_host.remember(m_host.memory); },
          .width = [this] { return queue_edge::widths{m_queue_width, measure::queue_least, queue_width(measure::queue_most, m_w)}; }}), m_news(m_tools), m_flyout([this] { close_flyout(); }), m_djs(m_tools),
      m_dialog(m_tools, [this] { close_dialog(); }, [this](int stop) { set_focus(&m_dialog, stop); }) {
    m_queue_way.jump(m_host.memory.queue_open ? 1.f : 0.f);
    s.listen(m_alive, m_tools.arrives<change>(m_alive, [this](change c) { changed(c); }));
    m_sign_in.open(!m_signed_in);
    follow_cover();
    take_up();
    if (!m_signed_in) m_sign_in.begin();
}

void frame::changed(change c) {
    if (c == change::connection) {
        m_covers.try_again();
        for (const auto of : {&frame::m_page_cover, &frame::m_playing_cover})
            if (!(this->*of).known) ask_colours(of);
        if (const bool in = m_tools.segno.connection() != connection::signed_out; in != m_signed_in) {
            close_flyout();
            close_dialog();
            let_go();
            m_signed_in = in;
            m_playing = false;
            m_playing_way.jump(0);
            const auto before = std::exchange(m_pages, page_stack(make_page(m_tools, section::home), section::home)); // of whoever has signed in now
            take_up(); // while what had the keyboard is still there
            m_sign_in.open(!in);
            if (!in) m_sign_in.begin();
        }
    }
    if (c == change::library) m_covers.try_again();
    if (c == change::live) {
        follow_cover();
        if (std::exchange(m_dj_words, dj_words(m_tools)) != m_dj_words) arrange();
    }
    m_news.changed(c);
    m_now_playing.changed(c);
    m_player_bar.changed(c);
    m_queue.changed(c);
    m_pages.top().changed(c);
    m_flyout.changed();
}

// ---- Colours ----------------------------------------------------------------------------------------------------------

void frame::take_colours() {
    const auto &page = m_page_cover.known, &playing = m_playing_cover.known;
    paints now = page ? page_paints(*page) : neutral_paints(m_host.light());
    put_tile(now, playing);
    m_page_colours.go(now);
    m_now_playing.wear(now_playing_paints(playing.value_or(standard_playing)), m_playing_cover.answered);
}

void frame::follow_page() {
    const cover_id now = m_signed_in ? m_pages.top().coloured_by() : cover_id{};
    if (now == m_page_cover.cover) return;
    m_page_cover = {now, {}};
    take_colours();
    ask_colours(&frame::m_page_cover);
}

// The last colours stay until there are others, also while nothing plays. The next song's are asked for ahead: Now Playing changes to them.
void frame::follow_cover() {
    const auto& l = m_tools.segno.live();
    if (l.now && l.now->cover != m_playing_cover.cover) {
        if (l.now->cover == m_next_cover.cover && m_next_cover.known) { // what failed ahead is asked for again
            m_playing_cover = m_next_cover;
            take_colours();
        } else {
            m_playing_cover.cover = l.now->cover;
            ask_colours(&frame::m_playing_cover);
            take_colours(); // Now Playing hears that it has to wait
        }
    }
    const auto* const next = next_in(l);
    if (!next || !next->song || next->song->cover == m_next_cover.cover) return;
    m_next_cover = {next->song->cover, {}};
    ask_colours(&frame::m_next_cover);
}

// Without an answer they are asked for again when the connection changes.
void frame::ask_colours(cover_colours_of frame::*of) {
    const cover_id cover = (this->*of).cover;
    (this->*of).answered = cover.id.empty();
    if (cover.id.empty()) {
        (this->*of).known = {};
        return take_colours();
    }
    m_tools.segno.cover(cover, cover_colours_side, m_alive, m_tools.answers<std::vector<uint32_t>>(m_alive, [this, of, cover](answer<std::vector<uint32_t>> a) {
        if (cover != (this->*of).cover) return;
        (this->*of).known = a.value ? std::optional(cover_colours(*a.value)) : std::nullopt;
        (this->*of).answered = true;
        take_colours();
    }));
}

void frame::windows_colours_changed() {
    take_colours();
    m_pages.top().shown(); // the others ask when they are in front again
}

// Later, in a message of its own: the menu has a loop that shows it, and the press that opens it is not over yet.
void frame::show_menu(menu m, const rect& at, opens how) {
    m_tools.box->post(m_alive, [this, m = std::move(m), at, how, alive = std::weak_ptr(m_alive)] {
        if (!m_tools.window) return hold({});
        const auto pixels = [&](float x) { return std::lround(x * m_painter.scale()); };
        RECT r{pixels(at.left), pixels(at.top), pixels(at.right), pixels(at.bottom)};
        MapWindowPoints(m_tools.window, nullptr, reinterpret_cast<POINT*>(&r), 2);
        const auto chosen = segno::show_menu(m_tools.window, r, how, m, colours(), with_keyboard() != nullptr);
        if (!alive.expired()) hold({});
        if (chosen) chosen(); // afterwards nothing of the frame is touched: it can be gone
    });
}

void frame::open_menu(const rect& button) {
    hold(tool::menu);
    show_menu(main_menu(m_tools), button, m_playing ? opens::above : opens::by_middle);
}

const paints& frame::colours() const { return m_playing_way.x > 0.5f ? m_now_playing.colours() : m_page_colours.to(); }

// ---- What is shown ----------------------------------------------------------------------------------------------------

part& frame::front_page() { return !m_signed_in ? m_sign_in : m_playing ? static_cast<part&>(m_now_playing) : m_pages.top(); }

std::vector<part*> frame::parts() {
    if (m_dialog.seen()) return {&m_dialog};
    if (m_flyout.seen()) return {&m_flyout};
    std::vector<part*> all;
    if (!m_signed_in) all = {&m_sign_in};
    else if (m_playing) all = {&m_now_playing};
    else if (!m_host.memory.queue_open) all = {&m_top_bar, &m_search, &m_bar_tools, &m_pages.top(), &m_player_bar};
    else all = {&m_top_bar, &m_search, &m_bar_tools, &m_pages.top(), &m_edge, &m_queue, &m_player_bar};
    if (m_news.seen()) all.push_back(&m_news);
    return all;
}
std::vector<said_words> frame::said() {
    std::vector<said_words> all;
    m_news.said(all);
    if (m_dialog.seen()) m_dialog.said(all);
    if (m_signed_in) m_pages.top().said(all);
    else m_sign_in.said(all);
    return all;
}
part* frame::find(point at) {
    // The queue's edge lies over what is at both sides of it.
    return m_signed_in && !m_playing && !keeps_keyboard() && m_host.memory.queue_open && inside(m_edge.area(), at) ? &m_edge : root::find(at);
}

void frame::take_up() {
    m_top_bar.show(m_pages.from(), m_pages.can_go(-1));
    m_bar_tools.show(m_host.memory.queue_open);
    // A window of its own lies over all that is drawn, so it is there only while the pages are. It shows what the results are for.
    if (m_signed_in && !m_playing && !m_dialog.seen()) m_search.open();
    else m_search.close();
    if (const std::wstring words = results() ? results()->words() : L""; words != m_search.text() && !m_typing) m_search.text(words);
    arrange();
    root::take_up(front_page());
}

void frame::come_from(float side) {
    m_page_side = side;
    m_page_way.jump(0);
    m_page_way.to = 1;
}

void frame::open(section s) {
    close_flyout();
    if (s == m_pages.from() && m_pages.at_section()) return;
    let_go();
    m_pages.open(make_page(m_tools, s), s);
    come_from(1);
    take_up();
}

void frame::open(std::unique_ptr<page> p) {
    const bool out_of_search = has_keyboard(m_search);
    push(std::move(p));
    if (out_of_search) go_into(m_pages.top());
}

void frame::push(std::unique_ptr<page> p) {
    close_flyout();
    show_now_playing(false);
    let_go();
    m_pages.open(std::move(p));
    come_from(1);
    take_up();
}

bool frame::close_over_page() {
    if (close_flyout()) return true;
    if (m_playing) show_now_playing(false);
    else if (m_queue_over && m_host.memory.queue_open) show_queue(false);
    else return false;
    return true;
}

void frame::go(int by) {
    if (!m_signed_in || m_dialog.seen() || (by < 0 && close_over_page()) || m_playing || !m_pages.can_go(by)) return;
    turn(by);
}

void frame::turn(int by) {
    close_flyout();
    let_go();
    m_pages.go(by);
    m_pages.top().shown();
    come_from(static_cast<float>(by));
    take_up();
}

// Back and Forward do not lead to it, and what was before it is in front (REQ-BRW-12).
void frame::forget_playlist(const std::string& id) {
    close_flyout();
    let_go();
    const page* const shown = &m_pages.top();
    const auto out = m_pages.drop([&](const page& p) {
        const auto* const one = dynamic_cast<const playlist_view*>(&p);
        return one && one->id() == id;
    });
    if (&m_pages.top() != shown) m_pages.top().shown(), come_from(-1);
    take_up(); // while what had the keyboard is still there
}

// Dislike or Skip Album, which wait for each other wherever they stand (REQ-QUE-07).
void frame::leave_album(bool dislike) {
    auto& s = m_tools.segno;
    const auto& l = s.live();
    if (m_leaving || !l.dj || !l.now || (dislike && l.now->album_id.empty())) return;
    left_album(true);
    const auto went_on = m_tools.arrives<outcome>(m_alive, [this](outcome) { left_album(false); });
    if (dislike) s.dislike_album(l.now->album_id, m_alive, went_on);
    else s.skip_album(m_alive, went_on);
}

void frame::left_album(bool begins) {
    m_leaving = begins;
    m_player_bar.changed(change::live);
    m_now_playing.changed(change::live);
}

// ---- Search -----------------------------------------------------------------------------------------------------------

void frame::searched() {
    const std::wstring words = m_search.text();
    const bool none = without_ends(words).empty();
    m_typing = true;
    if (results() && !none) results()->ask(words);
    else if (results() && m_pages.can_go(-1)) turn(-1);
    else if (!none) push(std::make_unique<search_page>(m_tools, words));
    m_typing = false;
}

void frame::leave_search() {
    m_search.text(L"");
    searched();
    set_focus(&m_pages.top(), -1);
}

bool frame::search_key(const key_press& k) {
    if (k.code == VK_DOWN && k.plain()) m_tools.box->post(m_alive, [this] { go_into(m_pages.top()); });
    else if ((k.ctrl && !k.alt && k.code == 'F') || (k.alt && !k.ctrl && (k.code == VK_LEFT || k.code == VK_RIGHT))) m_tools.box->post(m_alive, [this, k] { command(k); });
    else return false;
    return true;
}

void frame::toggle_queue() {
    if (m_playing) show_now_playing(false), show_queue(true);
    else show_queue(!m_host.memory.queue_open);
}

// ---- What lies over the page or beside it -----------------------------------------------------------------------------

void frame::open_flyout(const rect& button, bool above, flyout_look look, flyout::maker make) {
    m_flyout.open(button, above, std::move(look), std::move(make));
    go_over(m_flyout);
}

bool frame::close_flyout() {
    if (!m_flyout.seen()) return false;
    m_flyout.close();
    hold({});
    come_back();
    return true;
}

void frame::use(tool which, const rect& button) {
    switch (which) {
    case tool::menu: return open_menu(button);
    case tool::dj: open_djs(button); break;
    case tool::queues: open_flyout(button, m_playing, queues_look(), [this] { return queues_of(m_tools, [this] { save(); }); }); break;
    default: return toggle_queue();
    }
    hold(which);
}

void frame::hold(std::optional<tool> one) {
    m_bar_tools.hold(m_playing ? std::nullopt : one);
    m_now_playing.tools().hold(m_playing ? one : std::nullopt);
}

void frame::open_play_on(const rect& button) {
    open_flyout(button, true, devices_look(), [this] { return devices_of(m_tools.segno); });
}

void frame::open_djs(const rect& button) {
    m_djs.load(m_alive, [this] { m_flyout.changed(); });
    open_flyout(button, m_playing, dj_list::look(), [this] { return m_djs.content(); });
}

void frame::save() {
    if (auto q = save_queue(m_tools)) ask(std::move(*q));
}

void frame::ask(question q) {
    if (!m_signed_in || m_dialog.seen()) return;
    close_flyout();
    m_dialog.open(std::move(q));
    go_over(m_dialog, true);
    m_search.close(); // Windows' own field would lie over the dialog
}

void frame::close_dialog() {
    if (!m_dialog.seen()) return;
    m_dialog.close();
    take_up(); // the search is back
    come_back();
}

void frame::show_now_playing(bool on) {
    close_flyout();
    if (on == m_playing || !m_signed_in) return;
    let_go();
    m_playing = on;
    m_playing_way.to = on ? 1.f : 0.f;
    take_up();
    if (on) m_now_playing.shown();
}

void frame::show_queue(bool on) {
    close_flyout();
    if (on == m_host.memory.queue_open || !m_signed_in) return;
    let_go();
    m_host.memory.queue_open = on;
    m_queue_way.to = on ? 1.f : 0.f;
    m_host.remember(m_host.memory);
    take_up();
}

void frame::drag_queue(float wider_by) {
    // Kept as it is shown, so that a drag past the end does not have to come back all the way. Where there is no room to move, what was
    // chosen for a wider panel stays.
    const float now = m_drag_width > 0 ? queue_width(m_drag_width + wider_by, m_w) : 0;
    if (now == m_queue_width) return;
    m_host.memory.queue_width = now;
    arrange();
}

// ---- What the mouse carries -------------------------------------------------------------------------------------------

void frame::carry(dragged what) {
    root::carry();
    m_dragged = std::move(what);
}

void frame::carried(point at) {
    m_drag_at = at;
    if (m_playing) m_now_playing.list().carry(inside(m_now_playing.list().area(), at) ? std::optional(at) : std::nullopt, *m_dragged);
    else if (m_host.memory.queue_open) m_queue.carry(inside(m_queue.area(), at) ? std::optional(at) : std::nullopt, *m_dragged);
}

void frame::put_down(std::optional<point> at) {
    const auto what = std::exchange(m_dragged, std::nullopt);
    if (at) m_playing ? m_now_playing.list().drop(*what) : m_queue.drop(*what);
    m_now_playing.list().carry({}, *what);
    m_queue.carry({}, *what);
}

// ---- Places and time --------------------------------------------------------------------------------------------------

void frame::resize(float w, float h) {
    if (w != m_w || h != m_h) close_flyout(); // its button is somewhere else now
    m_w = w;
    m_h = h;
    arrange();
}

void frame::arrange() {
    m_queue_width = queue_width(m_host.memory.queue_width, m_w);
    const frame_layout l = lay_out(m_w, m_h, m_queue_width, m_queue_way.x);
    m_queue_over = l.queue_over;
    m_search.show(m_top_bar.lay(l.top_bar, dj_words(m_tools)), 0);
    m_bar_tools.lay(l.top_bar);
    m_pages.top().place(l.page);
    m_queue.lie_over_page(l.queue_over);
    m_queue.place(l.queue);
    m_edge.place(l.queue_edge);
    m_player_bar.place(l.player_bar);
    m_now_playing.place({0, 0, m_w, m_h});
    m_sign_in.place({0, 0, m_w, m_h});
    m_flyout.place({0, 0, m_w, m_h});
    m_dialog.place({0, 0, m_w, m_h});
    // Over what it covers least: the foot of the page or of Now Playing, and on the sign-in page the free bar, beside the menu's button.
    constexpr float beside_menu = measure::bar_side + measure::button + measure::button_gap;
    if (!m_signed_in) m_news.lay(beside_menu, m_w - beside_menu, (measure::bar + measure::news_line) / 2);
    else if (m_playing) m_news.lay(0, m_w, m_h - measure::news_up);
    else m_news.lay(l.page.left, std::min(l.page.right, l.queue.left), l.page.bottom - measure::news_up);
}

float frame::step(passed t) {
    follow_page();
    bool moving = m_page_colours.step(t);
    moving |= m_page_way.step(t);
    moving |= m_playing_way.step(t);
    m_now_playing.still(m_playing_way.x < 1);
    if (const float was = m_queue_way.x; m_queue_way.step(t) || m_queue_way.x != was) {
        moving = true;
        arrange();
    }
    // Also what is just being covered: its movements end too. What is covered whole does nothing.
    std::vector<part*> all{&m_news};
    if (!m_signed_in) all.push_back(&m_sign_in);
    if (m_signed_in && m_playing_way.x < 1) all.insert(all.end(), {&m_top_bar, &m_search, &m_bar_tools, &m_pages.top(), &m_edge, &m_queue, &m_player_bar});
    if (m_playing_way.x > 0) all.push_back(&m_now_playing);
    if (m_flyout.seen()) all.push_back(&m_flyout);
    if (m_dialog.seen()) all.push_back(&m_dialog);
    return std::min({next_step(moving), m_covers.step(t), step_parts(t, all)});
}

// ---- Keyboard ---------------------------------------------------------------------------------------------------------

bool frame::key(const key_press& k) {
    if (carries() && k.code == VK_ESCAPE) return cancel_press(), true;
    if (root::key(k)) return true;
    if (k.code == VK_ESCAPE && k.plain() && !m_dialog.seen()) return close_over_page();
    return give(m_dialog.seen() ? static_cast<part&>(m_dialog) : m_flyout.seen() ? m_flyout : front_page(), k); // scrolling keys, wherever the keyboard is
}

// Without a DJ there is no album to skip, and without songs no queue to leave: then these two keys are foobar2000's.
bool frame::command(const key_press& k) {
    const bool alt = k.alt && !k.ctrl && !k.shift, ctrl_alt = k.ctrl && k.alt && !k.shift, ctrl = k.ctrl && !k.alt && !k.shift;
    const live& l = m_tools.segno.live();
    const bool back = alt && k.code == VK_LEFT, forward = alt && k.code == VK_RIGHT, queue_key = ctrl_alt && k.code == 'Q', playing_key = ctrl_alt && k.code == 'N';
    const bool skip = ctrl_alt && k.code == VK_RIGHT && l.dj, fresh = ctrl && k.code == VK_BACK && (k.again || !l.entries.empty());
    const bool name = ctrl && k.code == 'S', find = ctrl && k.code == 'F';
    const bool play = k.plain() && k.code == VK_SPACE && !m_flyout.seen() && (l.now || !l.entries.empty()); // a button or a link has had it before
    if (!m_signed_in || !(back || forward || queue_key || playing_key || skip || fresh || name || find || play)) return false;
    if (m_dialog.seen()) return true; // it waits for its answer, and foobar2000 does nothing behind it
    if (k.again && (skip || fresh || name || play)) return true; // held, these would go through album after album and queue after queue
    if (back) go(-1);
    else if (forward) go(1);
    else if (queue_key) toggle_queue();
    else if (playing_key) show_now_playing(!m_playing);
    else if (skip) leave_album(false);
    else if (fresh) m_tools.segno.new_queue();
    else if (name) save();
    else if (play) go_on(m_tools.segno);
    else {
        show_now_playing(false);
        if (m_search.stops()) set_focus(&m_search, 0);
        m_search.select_all();
    }
    return true;
}

// ---- Drawing ----------------------------------------------------------------------------------------------------------

void frame::draw() {
    if (m_playing_way.x < 1) draw_pages();
    if (m_playing_way.x > 0) draw_now_playing();
    else m_playing_ground = {}; // a picture of the whole panel is not kept for nothing
    const paints c = on_over(m_playing_way.x > 0.5f ? m_now_playing.colours() : m_page_colours.now());
    m_painter.stand_on(c.ground);
    m_news.draw(m_painter, c);
    if (m_flyout.seen()) m_flyout.draw(m_painter, c);
    if (m_dialog.seen()) m_dialog.draw(m_painter, c);
    if (m_dragged) draw_dragged(m_painter, c, m_covers, *m_dragged, m_drag_at, {0, 0, m_w, m_h});
    m_covers.drawn();
}

void frame::draw_pages() {
    auto& p = m_painter;
    const paints& c = m_page_colours.now();
    p.stand_on(c.ground);
    p.ground({0, 0, m_w, m_h});
    if (!m_signed_in) return m_sign_in.draw(p, c);
    {
        const painter::moved coming(p, m_page_way.x, m_page_side * measure::page_shift * (1 - m_page_way.x), 0);
        m_pages.top().draw(p, c);
    }
    if (m_queue_way.x > 0) m_queue.draw(p, c);
    if (m_host.memory.queue_open) m_edge.draw(p, c);
    m_top_bar.draw(p, c);
    m_search.draw(p, c);
    m_bar_tools.draw(p, c);
    m_player_bar.draw(p, c);
}

// Its ground grows from the cover in the player bar. Cut by a circle's own shape: a layer as large as the window costs more.
void frame::draw_now_playing() {
    auto& p = m_painter;
    const paints& c = m_now_playing.ground_colours();
    m_playing_ground.lay(p, c, m_w, m_h, m_now_playing.shaded());
    const float t = m_playing_way.x;
    if (t < 1) {
        const point from = m_player_bar.cover();
        p.ground_circle(from, t * std::hypot(std::max(from.x, m_w - from.x), std::max(from.y, m_h - from.y)));
    } else p.ground({0, 0, m_w, m_h});
    // Its words come when the ground has reached them.
    const painter::moved coming(p, std::clamp(2 * t - 1, 0.f, 1.f), 0, 0);
    m_now_playing.draw(p, c);
}

} // namespace segno
