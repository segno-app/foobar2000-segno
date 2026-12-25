#pragma once

#include "draw/ground.h"
#include "ui/frame_layout.h"
#include "ui/page_stack.h"
#include "ui/player_bar.h"
#include "ui/queue_column.h"
#include "ui/root.h"
#include "ui/title_page.h"
#include "ui/top_bar.h"

#include <functional>
#include <vector>

namespace segno {

// What is remembered between two starts (FB-UI-04).
struct frame_memory {
    bool queue_open = false;
    float queue_width = 0; // 0: the usual width
    bool operator==(const frame_memory&) const = default;
};

// The whole panel: the bars, the page, the queue, and Now Playing or the sign-in page over them. It decides what is shown; how a
// part looks is the part's own matter.
//
// UI thread only; belongs to panel_window and ends with it. Painter and box come from there; the painter must live longer.
class frame : public root {
public:
    frame(painter& p, std::shared_ptr<post_box> box, frame_memory memory, std::function<void(const frame_memory&)> remember, bool signed_in);

    const page_tools& tools() const { return m_tools; }

    void open(section s);
    void open(std::unique_ptr<page> p); // from the page that is shown, for example an album
    bool can_go(int by) const { return m_pages.can_go(by); }
    void go(int by) override; // back first closes what lies over the page
    void show_now_playing(bool on);
    void show_queue(bool on);

    void resize(float w, float h) override;
    float step(passed t) override;
    void draw() override;
    // Changes at once and not with every frame of a movement: Windows takes up to 60 ms for a change in a large window.
    caption_colours caption() const override;
    void windows_colours_changed() override;

    bool key(const key_press& k) override; // also Esc and the keys that scroll
    bool command(const key_press& k) override;

private:
    std::vector<part*> parts() override;
    part* find(point at) override;
    part& front_page();
    void take_up();
    bool close_over_page();     // true: something lay over the page and goes
    void come_from(float side); // the page's way in: -1 left, 1 right
    void take_page_colours();
    void arrange();             // gives every part its place
    void drag_queue(float wider_by);
    void draw_pages();
    void draw_now_playing();

    std::function<void(const frame_memory&)> m_remember;
    frame_memory m_memory;
    const bool m_signed_in;
    bool m_playing = false; // Now Playing is open
    float m_w = 0, m_h = 0;
    float m_queue_width = 0, m_drag_width = 0; // now, and when a drag began
    bool m_queue_over = false;

    album_colours m_album = standard_album; // the shown page's
    colour_fade m_page_colours, m_playing_colours;
    ground m_page_ground, m_playing_ground;
    spring m_queue_way{0, 22}, m_playing_way{0, 9}, m_page_way{1, 24};
    float m_page_side = 0;

    cover_cache m_covers;
    page_tools m_tools; // before the pages, which use it
    page_stack m_pages;
    title_page m_now_playing{L"Now Playing"}, m_sign_in{L"Welcome to Segno"};
    top_bar m_top_bar;
    now_playing_bar m_playing_bar;
    player_bar m_player_bar;
    queue_column m_queue;
    queue_edge m_edge;
};

} // namespace segno
