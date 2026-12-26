#pragma once

#include "draw/ground.h"
#include "ui/bar_tools.h"
#include "ui/cover_flight.h"
#include "ui/dialog.h"
#include "ui/djs.h"
#include "ui/flyout.h"
#include "ui/frame_layout.h"
#include "ui/news.h"
#include "ui/now_playing.h"
#include "ui/page_stack.h"
#include "ui/page_way.h"
#include "ui/palettes.h"
#include "ui/player_bar.h"
#include "ui/queue_column.h"
#include "ui/root.h"
#include "ui/search_box.h"
#include "ui/search_page.h"
#include "ui/sign_in_page.h"
#include "ui/top_bar.h"
#include "window/popup_menu.h"

#include <functional>
#include <vector>

namespace segno {

// What foobar2000's side gives the frame. light and by_year are asked again after windows_colours_changed().
struct frame_host {
    HWND window = nullptr; // where a page puts controls of Windows, and what a menu opens at; null in tests without one
    frame_memory memory;
    std::function<void(const frame_memory&)> remember = [](const frame_memory&) {};
    std::function<bool()> light = [] { return false; };   // whether pages without colours of their own are light
    std::function<bool()> by_year = [] { return false; }; // whether an artist's albums are one list by year (FB-UI-12)
};

// The whole panel: the bars, the page, the queue, and Now Playing or the sign-in page over them. It decides what is shown; how a
// part looks is the part's own matter.
//
// UI thread only; belongs to panel_window and ends with it. Painter, window and box come from there; painter and service must live
// longer.
class frame : public root {
public:
    frame(painter& p, service& s, std::shared_ptr<post_box> box, frame_host host);

    const page_tools& tools() const { return m_tools; }
    const page_way& way() const { return m_way; }
    const cover_flight& flight() const { return m_flight; }

    void open(section s);
    void open(std::unique_ptr<page> p); // from the page that is shown, for example an album; out of the search box the keyboard comes along
    bool can_go(int by) const { return m_pages.can_go(by); }
    void go(int by) override; // back first closes what lies over the page
    void show_now_playing(bool on);
    void show_queue(bool on);

    void resize(float w, float h) override;
    float step(passed t) override;
    void draw() override;
    // On the way to another page they change once, when the circle has passed half of it: Windows takes up to 60 ms for a change of the
    // caption in a large window.
    const paints& colours() const override;
    void windows_colours_changed() override;

    bool key(const key_press& k) override; // also Esc and the keys that scroll
    bool command(const key_press& k) override;

    std::vector<part*> parts() override;
    std::vector<said_words> said() override;

private:
    part* find(point at) override;
    bool keeps_keyboard() const override { return m_flyout.seen() || m_dialog.seen(); }
    part& front_page();
    void take_up();
    bool close_over_page();     // true: something lay over the page and goes
    void push(std::unique_ptr<page> p); // on top of the others
    void turn(int by);          // the page before or after

    // The way from what is in front to what is then (FB-UI-07). change: puts it there.
    struct opening {
        std::optional<shown_cover> large; // of what opens
        used_place from;
        page_way::pace in;
    };
    void lead_to(const opening& to, const std::function<void()>& change);
    void lead_back(part& to, point there, page_way::pace out, const std::function<void()>& change);
    void lead_at_once(const std::function<void()>& change);
    page_look front_look() const;
    page_look left_look(); // the same with its picture
    std::optional<shown_cover> front_cover() const;
    void look_for_covers(part& in); // m_covers knows then where they stand, as if it had been drawn
    search_page* results() const { return dynamic_cast<search_page*>(&m_pages.top()); }
    void searched();            // other words are in the box
    void leave_search();        // Esc in it
    bool search_key(const key_press& k);
    void toggle_queue();
    void changed(change c);
    void take_colours(bool moving = true); // the page's own
    void follow_page();         // whose colours it has
    void follow_cover();        // the playing one's, for Now Playing and its tile in the player bar
    void colours_came();
    void pressed() override;
    bool search_shows() const;
    bool page_active() const { return m_signed_in && !m_playing && !m_dialog.seen() && !m_flyout.seen() && !m_way.moves() && !m_switching; }
    void sync_active();
    void open_menu(const rect& button);
    void open_flyout(const rect& button, bool above, flyout_look look, flyout::maker make);
    bool close_flyout();        // true: there was one
    void use(tool which, const rect& button);
    void hold(std::optional<tool> one); // the tool whose flyout or menu is open
    void open_djs(const rect& button);
    void open_play_on(const rect& button);
    void save();                // the queue as a playlist
    void ask(question q);
    void show_menu(menu m, const rect& at, opens how);
    void forget_playlist(const std::string& id);
    void leave_album(bool dislike);
    void left_album(bool begins);
    void close_dialog();
    void arrange();             // gives every part its place
    void drag_queue(float wider_by);
    void carry(dragged what);
    void carried(point at) override;
    void put_down(std::optional<point> at) override;
    void draw_front(const page_way::circle* to, bool with_flight = true); // whole, or as far as its circle has come
    void draw_page(part& page, const paints& c, const page_way::circle* to, bool with_flight = true);

    frame_host m_host;
    bool m_signed_in;
    bool m_playing = false; // Now Playing is open
    bool m_typing = false;  // the pages change by what is typed: the box keeps it
    float m_w = 0, m_h = 0;
    float m_queue_width = 0, m_drag_width = 0; // now, and when a drag began
    bool m_queue_over = false;
    bool m_leaving = false; // the DJ is on its way to another album, for whichever button or key

    cover_id m_page_cover, m_playing_cover;         // whose colours the page has, and Now Playing with the tile
    std::optional<cover_palette> m_playing_palette; // the last one that is known: of the playing song, or of one before
    paints m_page_colours;
    ground m_playing_ground;
    spring m_queue_way{0, 22};
    bool m_at_once = false; // see passed
    std::optional<dragged> m_dragged; // while the mouse carries it
    point m_drag_at{};

    pictures m_covers;
    std::shared_ptr<const void> m_alive = std::make_shared<char>();
    page_tools m_tools; // before the pages, which use it
    palettes m_palettes;
    page_stack m_pages;
    page_way m_way;
    bool m_moved = false; // in the last frame
    bool m_switching = false; // a page switch is running: nothing may re-activate the leaving page
    page* m_active_page = nullptr;
    cover_flight m_flight;
    now_playing m_now_playing;
    sign_in_page m_sign_in;
    top_bar m_top_bar;
    search_box m_search;
    bar_tools m_bar_tools;
    player_bar m_player_bar;
    queue_column m_queue;
    queue_edge m_edge;
    news m_news;
    flyout m_flyout;
    dj_list m_djs;
    dialog m_dialog;
    float m_dj_words = 0; // the room for the name of the DJ that plays
};

} // namespace segno
