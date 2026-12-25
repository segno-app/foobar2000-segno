#pragma once

#include "draw/ground.h"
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

// The playing song over the whole panel: its large cover, the part of the queue that plays, the buttons, and the waveform along the
// panel's foot (FB-UI-03, REQ-QUE-08).
class now_playing : public page {
public:
    now_playing(const page_tools& t, std::function<void()> close);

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
    struct large_cover : music_handle {
        explicit large_cover(now_playing& n) : music_handle(n.m_tools, 1, [&n] { return dragged_playing(n.m_tools.segno.live()); }), of(n) {}
        void lay(const rect& r) { place(r), m_buttons[0].at = r; }
        void draw(painter& p, const paints& c) override;
        void pressed(int) override { of.m_close(); }
        std::wstring words_of(int) const override { return L"Close Now Playing"; }
        std::wstring keys_of(int) const override { return L"Esc"; }
        now_playing& of;
        steady_cover cover;
    };
    void show_list(bool other_music);
    void lay();

    const page_tools& m_tools;
    const std::function<void()> m_close;
    std::string m_shown; // the queue and its part in the list
    bool m_low = false;  // little room beside the cover: a smaller title
    rect m_title{}, m_gone{}, m_all{};
    large_cover m_cover;
    links m_artist, m_album;
    stars m_stars;
    queue_list m_list;
    transport m_transport;
    waveform m_wave;
};

// What is its own in the bar over it: closing in the place of Back, and where it plays.
class now_playing_bar : public composite {
public:
    now_playing_bar(const page_tools& t, std::function<void()> close, std::function<void(const rect&)> open_play_on);
    void changed(change c) { m_output.changed(c); }
    void place(const rect& area) override;

private:
    struct close_button : buttons {
        explicit close_button(std::function<void()> f) : buttons(1), close(std::move(f)) {}
        void lay(const rect& r) { place(r), m_buttons[0].at = r; }
        void draw(painter& p, const paints& c) override;
        void pressed(int) override { close(); }
        std::wstring words_of(int) const override { return L"Close Now Playing"; }
        std::wstring keys_of(int) const override { return L"Esc"; }
        const std::function<void()> close;
    };
    const page_tools& m_tools;
    close_button m_close;
    output m_output;
};

} // namespace segno
