#pragma once

#include "draw/ground.h"
#include "draw/headline.h"
#include "ui/bar_tools.h"
#include "ui/buttons.h"
#include "ui/links.h"
#include "ui/music_handle.h"
#include "ui/output.h"
#include "ui/queue_list.h"
#include "ui/stars.h"
#include "ui/cover_picture.h"
#include "ui/transport.h"
#include "ui/waveform.h"

namespace segno {

// The playing song over the whole panel: its large cover, the part of the queue that plays, one row with the times, the buttons and
// the tools, and the waveform along the panel's foot (FB-UI-03, REQ-QUE-08).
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
    rect shaded() const; // the cover, which throws a shadow on the ground
    std::wstring name() const override { return L"Now Playing"; }
    void shown() override;     // it opens: the list shows the playing song
    void changed(change c) override;
    void place(const rect& area) override;
    float step(passed t) override;
    void draw_words(painter& p, const paints& c) override;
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
        void draw(painter& p, const paints& c) override;
        void pressed(int) override { of.m_do.close(); }
        std::wstring words_of(int) const override { return L"Close Now Playing"; }
        std::wstring keys_of(int) const override { return L"Esc"; }
        now_playing& of;
        steady_cover cover;
    };
    void show_list(bool other_music);
    void lay();
    void lay_row(float middle, float left, float right);

    const page_tools& m_tools;
    const actions m_do;
    std::string m_shown; // the queue and its part in the list
    headline m_title;
    rect m_title_place{}, m_times{};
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
