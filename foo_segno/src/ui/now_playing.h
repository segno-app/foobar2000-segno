#pragma once

#include "draw/cover_sheet.h"
#include "ui/bar_tools.h"
#include "ui/buttons.h"
#include "ui/links.h"
#include "ui/music_handle.h"
#include "ui/output.h"
#include "ui/queue_list.h"
#include "ui/stars.h"
#include "ui/cover_picture.h"
#include "ui/song_change.h"
#include "ui/transport.h"
#include "ui/waveform.h"

namespace segno {

// The playing song over the whole panel: its large cover, the part of the queue that plays, one row with the times, the buttons and
// the tools, and the waveform along the panel's foot (FB-UI-03, REQ-QUE-08). It keeps its own colours: while one song gives way to the
// next it is drawn once in those of each (song_change.h).
class now_playing : public page {
public:
    struct actions {
        std::function<void()> close;
        std::function<void(const rect&)> play_on; // where its button stands, as for the tools
        std::function<void(tool, const rect&)> use;
    };
    now_playing(const page_tools& t, actions a);

    bar_tools& tools() { return m_bar_tools; }
    queue_list& list() { return m_list; } // for what is dropped there
    // The playing cover's colours. known: they are this song's; else still the last one's, and the page waits for them a moment.
    void wear(const paints& c, bool known);
    void still(bool on); // nobody sees all of it: every change is at its end at once
    const paints& ground_colours() const { return m_change.under().colours; } // of what draw() stands on
    const paints& colours() const { return m_change.seen().colours; } // for what stands outside of it: the caption, menus, a flyout
    const song_change& way() const { return m_change; }
    rect shaded() const; // the cover, which throws a shadow on the ground, or nothing while it is not in its full place
    std::optional<shown_cover> large() const override;
    std::wstring name() const override { return L"Now Playing"; }
    void shown() override;     // it opens: the list shows the playing song
    void unfold() { m_wave.rise(); } // from nothing. The circle begins in the waveform, so it has reached it at once.
    void changed(change c) override;
    void place(const rect& area) override;
    float step(passed t) override;
    void draw(painter& p, const paints& c) override; // on a ground that is laid already
    bool press(point at, mouse_press c) override;
    void release(point at) override;
    bool key(const key_press& k) override; // N and P, and the arrow keys left and right (FB-UI-06)
    menu menu_at(std::optional<point> at) override;

private:
    struct close_button : buttons {
        explicit close_button(const std::function<void()>& f) : buttons(1), close(f) {}
        void lay(const rect& r) { place(r), m_buttons[0].at = r; }
        void draw(painter& p, const paints& c) override;
        void pressed(int) override { close(); }
        std::wstring words_of(int) const override { return L"Close Now Playing"; }
        std::wstring keys_of(int) const override { return L"Esc"; }
        const std::function<void()>& close;
    };
    struct large_cover : music_handle {
        explicit large_cover(now_playing& n) : music_handle(n.m_tools, 1, [&n] { return dragged_playing(n.m_tools.segno.live()); }), of(n) {}
        void lay(const rect& r) { place(r), m_buttons[0].at = r; }
        void prepare(painter& p, const paints& c); // before anything is drawn
        void draw_shades(painter& p) const;        // on each ground, while it moves
        void draw(painter& p, const paints& c) override;
        void hover(std::optional<point> at) override { music_handle::hover(of.m_change.moves() || of.m_still ? std::nullopt : at); } // not while it flies
        bool flat() const { return m_lean.flat(); }
        void pressed(int) override { of.m_do.close(); }
        std::wstring words_of(int) const override { return L"Close Now Playing"; }
        std::wstring keys_of(int) const override { return L"Esc"; }
        now_playing& of;
        steady_cover cover;
        std::optional<cover_id> before; // the one that leaves
        cover_sheet sheet, sheet_before;
    };
    bool cover_stands() const { return !m_change.moves() && m_full.x == 1 && m_cover.flat(); } // flat and at its full size, as a part of the ground
    bool away() const; // it flies to its place, or from it
    bool other_song() const; // than the one that is shown
    void begin();            // the change to it
    void show_song();        // its words
    void show_list(bool other_music);
    void draw_look(painter& p, const playing_look& look, bool newest);
    void lay();
    void lay_row(float middle, float left, float right);

    const page_tools& m_tools;
    const actions m_do;
    std::string m_shown; // the queue and its part in the list
    std::optional<live::playing> m_song; // whose words are shown
    int m_row = -1;                      // its place in the queue
    song_change m_change;
    spring m_full{1, 10}; // the size of the cover, 0 while the music is paused
    paints m_colours;
    bool m_known = true, m_late = false; // see wear(); late: the song did not wait any longer for them
    std::optional<float> m_waits;        // how long the next song has waited for its colours
    bool m_still = true;
    std::optional<point> m_mouse;        // while a press or a release is worked on
    struct click {
        point at;
        float left; // seconds that it counts
    };
    std::optional<click> m_clicked; // that started a song of the list
    rect m_times{};
    close_button m_close;
    large_cover m_cover;
    links m_artist, m_album;
    stars m_stars;
    queue_list m_list;
    transport m_transport;
    output m_output;
    bar_tools m_bar_tools;
    waveform m_wave;
};

} // namespace segno
