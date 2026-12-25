#pragma once

#include "draw/ground.h"
#include "ui/bar_tools.h"
#include "ui/dialog.h"
#include "ui/djs.h"
#include "ui/flyout.h"
#include "ui/frame_layout.h"
#include "ui/news.h"
#include "ui/now_playing.h"
#include "ui/page_stack.h"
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

    void open(section s);
    void open(std::unique_ptr<page> p); // from the page that is shown, for example an album; out of the search box the keyboard comes along
    bool can_go(int by) const { return m_pages.can_go(by); }
    void go(int by) override; // back first closes what lies over the page
    void show_now_playing(bool on);
    void show_queue(bool on);

    void resize(float w, float h) override;
    float step(passed t) override;
    void draw() override;
    // Changes at once and not with every frame of a movement: Windows takes up to 60 ms for a change in a large window.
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
    search_page* results() const { return dynamic_cast<search_page*>(&m_pages.top()); }
    void searched();            // other words are in the box
    void leave_search();        // Esc in it
    bool search_key(const key_press& k);
    void toggle_queue();
    void come_from(float side); // the page's way in: -1 left, 1 right
    void changed(change c);
    void take_colours();
    void follow_page();         // whose colours it has
    void follow_cover();        // the playing one's, for Now Playing and its tile in the player bar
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
    void draw_pages();
    void draw_now_playing();

    frame_host m_host;
    bool m_signed_in;
    bool m_playing = false; // Now Playing is open
    bool m_typing = false;  // the pages change by what is typed: the box keeps it
    float m_w = 0, m_h = 0;
    float m_queue_width = 0, m_drag_width = 0; // now, and when a drag began
    bool m_queue_over = false;
    bool m_leaving = false; // the DJ is on its way to another album, for whichever button or key

    struct cover_colours_of {
        cover_id cover; // whose they are, or will be
        std::optional<cover_palette> known;
        bool answered = false; // also when there are none
    };
    cover_colours_of m_page_cover, m_playing_cover, m_next_cover;
    void ask_colours(cover_colours_of frame::*of);
    colour_fade m_page_colours;
    ground m_playing_ground;
    spring m_queue_way{0, 22}, m_playing_way{0, 9}, m_page_way{1, 24};
    float m_page_side = 0;
    std::optional<dragged> m_dragged; // while the mouse carries it
    point m_drag_at{};

    pictures m_covers;
    std::shared_ptr<const void> m_alive = std::make_shared<char>();
    page_tools m_tools; // before the pages, which use it
    page_stack m_pages;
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
