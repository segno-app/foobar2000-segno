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

constexpr page_way::pace grows{measure::page_open, ease_out}, shrinks{measure::page_back, ease_out};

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
          [this](const std::string& id) { forget_playlist(id); }, [this](bool dislike) { leave_album(dislike); }, m_leaving, m_alive, m_host.by_year,
          [this](part& p, int stop) { set_focus(&p, stop); }},
      m_palettes(m_tools, [this] { colours_came(); }), m_pages(make_page(m_tools, section::home), section::home),
      m_way({.page = m_pages.top().number(), .colours = m_page_colours}), m_flight(m_covers),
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
    take_colours();
    take_up();
    m_way.jump(front_look());
    if (!m_signed_in) m_sign_in.begin();
}

void frame::changed(change c) {
    if (c == change::connection) {
        m_covers.try_again();
        m_palettes.try_again();
        if (const bool in = m_tools.segno.connection() != connection::signed_out; in != m_signed_in) {
            close_flyout();
            close_dialog();
            let_go();
            const auto before = std::make_shared<page_stack>(make_page(m_tools, section::home), section::home); // of whoever has signed in now
            const auto change = [this, in, before] {
                m_signed_in = in;
                m_playing = false;
                std::swap(m_pages, *before);
            };
            if (in) lead_to({{}, m_used, grows}, change);
            else lead_at_once(change);
            m_sign_in.open(!in);
            if (!in) m_sign_in.begin();
        }
    }
    if (c == change::library) m_covers.try_again();
    if (c == change::live) {
        follow_cover();
        take_colours();
        if (std::exchange(m_dj_words, dj_words(m_tools)) != m_dj_words) arrange();
    }
    m_news.changed(c);
    const std::wstring title = m_now_playing.way().newest().title.words();
    m_now_playing.changed(c);
    m_player_bar.changed(c);
    if (page_look* const gone = m_way.leaving(m_now_playing.number()); gone && title != m_now_playing.way().newest().title.words()) {
        m_flight.end(); // its cover is another now
        gone->picture = m_painter.painted_now(m_w, m_h, [this] { draw_page(m_now_playing, m_now_playing.ground_colours(), nullptr); });
    }
    m_queue.changed(c);
    m_pages.top().changed(c);
    m_flyout.changed();
}

// ---- Colours ----------------------------------------------------------------------------------------------------------

void frame::take_colours(bool moving) {
    m_page_cover = m_signed_in ? m_pages.top().coloured_by() : cover_id{};
    if (m_signed_in) m_palettes.learn(m_page_cover, m_pages.top().coloured_with());
    const auto& its = m_palettes.of(m_page_cover).colours;
    paints now = its ? page_paints(*its) : neutral_paints(m_host.light());
    put_tile(now, m_playing_palette);
    const bool in_front = !m_playing && m_way.front().page == front_look().page;
    if (moving && !m_at_once && in_front && now.ground != m_page_colours.ground) {
        page_look left = left_look();
        m_page_colours = now;
        page_look next = front_look();
        next.again = true;
        const auto large = front_cover();
        const point from = centre(large ? large->at : next.words);
        return m_way.open(std::move(next), from, grows, std::move(left));
    }
    m_page_colours = now;
    if (in_front) m_way.front().colours = now;
}

void frame::follow_page() {
    if (m_page_cover != (m_signed_in ? m_pages.top().coloured_by() : cover_id{})) take_colours();
}

// The last colours stay until there are others, also while nothing plays. The next song's are asked for ahead: Now Playing changes to them.
void frame::follow_cover() {
    const auto& l = m_tools.segno.live();
    bool known = true;
    if (l.now) {
        if (std::exchange(m_playing_cover, l.now->cover) != l.now->cover) m_palettes.forget_failed(l.now->cover); // what failed ahead is asked for again
        const auto& its = m_palettes.of(l.now->cover);
        known = its.answered;
        if (known) m_playing_palette = its.colours;
    }
    m_now_playing.wear(now_playing_paints(m_playing_palette.value_or(standard_playing)), known);
    if (const auto* const next = next_in(l); next && next->song) m_palettes.of(next->song->cover);
}

void frame::colours_came() {
    follow_cover();
    take_colours();
}

// A page that opens from a cover is there when the button is let go: its colours are asked for now.
void frame::pressed() {
    if (const auto one = m_covers.in(m_used.in)) m_palettes.of(one->face.cover);
}

void frame::windows_colours_changed() {
    m_way.finish();
    m_flight.end();
    follow_cover();
    take_colours(false);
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

const paints& frame::colours() const {
    const page_look& seen = m_way.seen();
    return m_signed_in && m_playing && &seen == &m_way.front() ? m_now_playing.colours() : seen.colours;
}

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
    if (!m_signed_in || m_playing || m_dialog.seen()) m_search.close();
    else if (search_shows()) m_search.open();
    if (const std::wstring words = results() ? results()->words() : L""; words != m_search.text() && !m_typing) m_search.text(words);
    sync_active();
    arrange();
    root::take_up(front_page());
}

void frame::sync_active() {
    page* const want = page_active() ? &m_pages.top() : nullptr;
    if (m_active_page && m_active_page != want) std::exchange(m_active_page, nullptr)->active(false);
    if (want && m_active_page != want) (m_active_page = want)->active(true);
}

// ---- From page to page ------------------------------------------------------------------------------------------------

page_look frame::front_look() const {
    const bool all = !m_signed_in || m_playing;
    return {.page = (!m_signed_in ? static_cast<const part&>(m_sign_in) : m_playing ? static_cast<const part&>(m_now_playing) : m_pages.top()).number(),
        .colours = m_signed_in && m_playing ? m_now_playing.colours() : m_page_colours, .words = all ? rect{0, 0, m_w, m_h} : m_pages.top().area()};
}

page_look frame::left_look() {
    page_look left = front_look();
    left.again = m_way.front().again;
    if (!m_at_once) left.picture = m_painter.painted_now(m_w, m_h, [this] { draw_front(nullptr, false); });
    m_covers.forget_shown();
    return left;
}

std::optional<shown_cover> frame::front_cover() const { return !m_signed_in ? std::nullopt : m_playing ? m_now_playing.large() : m_pages.top().large(); }

void frame::look_for_covers(part& in) {
    m_covers.forget_shown();
    if (m_at_once) return;
    m_painter.painted_now(1, 1, [&] { // onto nothing
        const painter::reached nothing(m_painter, {}, 0, 1);
        m_painter.cut({0, 0, m_w, m_h});
        in.draw(m_painter, m_page_colours);
        m_painter.uncut();
    });
}

void frame::lead_to(const opening& to, const std::function<void()>& change) {
    auto cover = to.large ? m_covers.like(to.large->face, to.from.in, to.from.at) : std::nullopt;
    if (const auto had = front_cover(); m_playing && had && to.large && had->face == to.large->face) cover = had;
    if (cover) m_covers.leave_out(cover);
    else m_flight.end();
    page_look left = left_look();
    {
        struct guard {
            bool& on;
            explicit guard(bool& v) : on(v) { on = true; }
            ~guard() { on = false; }
        } hold_off(m_switching);
        sync_active();
        change();
        take_up();
        take_colours();
        page_look next = front_look();
        const colour from_shade = left.colours.shade, to_shade = next.colours.shade;
        m_way.open(std::move(next), cover ? centre(cover->at) : to.from.at, to.in, std::move(left));
        if (const auto large = front_cover(); cover && large) m_flight.out(*cover, *large, from_shade, to_shade);
        else m_flight.end();
    }
    sync_active();
}

// The cover's place there is looked up by whose it is, not remembered: the page may have scrolled or changed meanwhile.
void frame::lead_back(part& to, point there, page_way::pace out, const std::function<void()>& change) {
    const auto large = front_cover();
    if (large) look_for_covers(to);
    auto home = large ? m_covers.like(large->face, to.area(), there) : std::nullopt;
    if (home && large->face.cover.id.empty() && large->face.four.empty() && !inside(home->at, there)) home.reset(); // it can be anyone's
    if (home) m_covers.leave_out(large);
    else m_flight.end();
    page_look left = left_look();
    {
        struct guard {
            bool& on;
            explicit guard(bool& v) : on(v) { on = true; }
            ~guard() { on = false; }
        } hold_off(m_switching);
        sync_active();
        change();
        take_up();
        take_colours();
        page_look next = front_look();
        const colour to_shade = next.colours.shade, large_shade = left.colours.shade;
        m_way.back(std::move(next), home ? centre(home->at) : there, out, std::move(left));
        if (home) m_flight.home(*home, *large, to_shade, large_shade);
    }
    sync_active();
}

void frame::lead_at_once(const std::function<void()>& change) {
    {
        struct guard {
            bool& on;
            explicit guard(bool& v) : on(v) { on = true; }
            ~guard() { on = false; }
        } hold_off(m_switching);
        sync_active();
        change();
        take_up();
        take_colours();
        m_flight.end();
        m_way.jump(front_look());
    }
    sync_active();
}

void frame::open(section s) {
    close_flyout();
    if (s == m_pages.from() && m_pages.at_section()) return;
    let_go();
    lead_to({{}, m_used, grows}, [&] { m_pages.open(make_page(m_tools, s), s, m_used.at); });
}

void frame::open(std::unique_ptr<page> p) {
    const bool out_of_search = has_keyboard(m_search);
    push(std::move(p));
    if (out_of_search) go_into(m_pages.top());
}

void frame::push(std::unique_ptr<page> p) {
    close_flyout();
    let_go();
    const auto large = p->large();
    const auto change = [&] {
        m_playing = false;
        m_pages.open(std::move(p), m_typing ? std::nullopt : std::optional(m_used.at));
    };
    if (m_typing) lead_at_once(change);
    else lead_to({large, m_used, grows}, change);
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
    page& to = m_pages.next(by);
    to.place(m_pages.top().area());
    const auto change = [&] {
        m_pages.go(by);
        to.shown();
    };
    const auto at = m_pages.opened_at(std::max(by, 0));
    if (!at || m_typing) lead_at_once(change);
    else if (by < 0) lead_back(to, *at, shrinks, change);
    else lead_to({to.large(), {m_pages.top().area(), *at}, grows}, change);
}
// Back and Forward do not lead to it, and what was before it is in front (REQ-BRW-12).
void frame::forget_playlist(const std::string& id) {
    close_flyout();
    let_go();
    std::vector<std::unique_ptr<page>> out; // until nothing has the keyboard there any more
    lead_at_once([&] {
        const page* const shown = &m_pages.top();
        out = m_pages.drop([&](const page& p) {
            const auto* const one = dynamic_cast<const playlist_view*>(&p);
            return one && one->id() == id;
        });
        if (&m_pages.top() != shown) m_pages.top().shown();
    });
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
    sync_active();
    go_over(m_flyout);
}

bool frame::close_flyout() {
    if (!m_flyout.seen()) return false;
    m_flyout.close();
    hold({});
    come_back();
    sync_active();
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
    sync_active();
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
    const auto change = [this, on] {
        if (on && !m_way.leaving(m_now_playing.number())) m_now_playing.unfold(); // one that only turns round keeps its waveform
        m_playing = on;
        if (on) m_now_playing.shown();
    };
    const rect& bar = m_player_bar.area();
    if (on) lead_to({m_now_playing.large(), {bar, m_player_bar.cover()}, {measure::playing_open, ease_out}}, change);
    else lead_back(m_player_bar, m_player_bar.cover(), {measure::playing_close, ease_out}, change);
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
    if (w != m_w || h != m_h) {
        close_flyout(); // its button is somewhere else now
        m_way.finish();
        m_flight.end();
    }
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

// The search is a window of its own, over all that is drawn: it comes when the page has come there.
bool frame::search_shows() const {
    return m_signed_in && !m_playing && !m_dialog.seen() && m_way.at(centre(m_search.area()), {0, 0, m_w, m_h}).page == m_pages.top().number();
}

float frame::step(passed t) {
    m_at_once = t.at_once;
    follow_page();
    bool moving = m_way.step(t);
    moving |= m_flight.step(t);
    m_flight.follow(front_cover());
    m_now_playing.still(!m_playing || m_way.moves());
    // Later: while Windows makes one it sends messages, and with each of them comes a step.
    if (m_tools.window && !m_search.is_open() && search_shows()) m_tools.box->post(m_alive, [this] { if (search_shows()) m_search.open(), arrange(); });
    sync_active();
    if (const float was = m_queue_way.x; m_queue_way.step(t) || m_queue_way.x != was) {
        moving = true;
        arrange();
    }
    std::vector<part*> all{&m_news};
    if (!m_signed_in) all.push_back(&m_sign_in);
    else if (m_playing) all.push_back(&m_now_playing);
    else all.insert(all.end(), {&m_top_bar, &m_search, &m_bar_tools, &m_pages.top(), &m_edge, &m_queue, &m_player_bar});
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
        m_search.open(), arrange(); // the keyboard goes there now
        if (m_search.stops()) set_focus(&m_search, 0);
        m_search.select_all();
    }
    return true;
}

// ---- Drawing ----------------------------------------------------------------------------------------------------------

void frame::draw() {
    auto& p = m_painter;
    if (!m_way.can_draw(p.device())) {
        m_way.finish();
        m_flight.end();
    }
    const rect all{0, 0, m_w, m_h};
    m_covers.forget_shown();
    m_way.draw(p, all, [this](const page_way::circle* to) { draw_front(to); });
    if (std::exchange(m_moved, m_way.moves()) && !m_moved) p.give_back_memory();
    if (!m_playing) m_playing_ground = {}; // a picture of the whole panel is not kept for nothing
    m_search.stand_on(m_way.at(centre(m_search.area()), all).colours);
    m_flight.draw(p, m_way.front().colours);
    const paints c = on_over(colours());
    p.stand_on(c.ground);
    m_news.draw(p, c);
    if (m_flyout.seen()) m_flyout.draw(p, c);
    if (m_dialog.seen()) m_dialog.draw(p, c);
    if (m_dragged) draw_dragged(p, c, m_covers, *m_dragged, m_drag_at, all);
    m_covers.drawn();
}

void frame::draw_front(const page_way::circle* to, bool with_flight) {
    draw_page(front_page(), m_signed_in && m_playing ? m_now_playing.ground_colours() : m_page_colours, to, with_flight);
}

// The ground is cut by the circle's own shape, and the page's pieces come one by one. Only for the bars a layer cuts what is drawn: they are
// the same on every page, so nothing of them comes or goes, and the edge runs through them.
void frame::draw_page(part& page, const paints& c, const page_way::circle* to, bool with_flight) {
    auto& p = m_painter;
    const rect all{0, 0, m_w, m_h};
    const float radius = to ? to->radius(all) : 0;
    std::optional<painter::within_circle> cut;
    if (to && to->to.again) cut.emplace(p, to->from, radius);
    const bool in_pieces = to && !cut;
    if (&page == &m_now_playing) m_playing_ground.lay(p, c, m_w, m_h, m_now_playing.shaded());
    else p.stand_on(c.ground);
    if (in_pieces) p.ground_circle(to->from, radius);
    else p.ground(all);
    if (with_flight && m_flight.flies() && &page == &front_page()) m_flight.draw_shade(p);
    {
        std::optional<painter::reached> pieces;
        if (in_pieces) pieces.emplace(p, to->from, radius, reach(to->from, all));
        page.draw(p, c);
    }
    if (&page == &m_now_playing || &page == &m_sign_in) return;
    if (in_pieces) cut.emplace(p, to->from, radius);
    if (m_queue_way.x > 0) m_queue.draw(p, c);
    if (m_host.memory.queue_open) m_edge.draw(p, c);
    m_top_bar.draw(p, c);
    m_search.draw(p, c);
    m_bar_tools.draw(p, c);
    m_player_bar.draw(p, c);
}

} // namespace segno
