#pragma once

#include "draw/ground.h"
#include "ui/buttons.h"
#include "ui/links.h"
#include "ui/song_list.h"
#include "ui/stars.h"
#include "ui/steady_cover.h"
#include "ui/transport.h"
#include "ui/volume.h"
#include "ui/waveform.h"

namespace segno {

// The playing song over the whole panel: its large cover, the part of the queue that plays, the buttons, and the waveform along the
// panel's foot (FB-UI-03, REQ-QUE-08).
class now_playing : public page {
public:
    now_playing(const page_tools& t, std::function<void()> close);

    light_place light() const; // behind the cover, for the ground
    void shown() override;     // it opens: the list shows the playing song
    void changed(change c) override;
    void place(const rect& area) override;
    float step(passed t) override;
    void draw_words(painter& p, const paints& c) override;
    menu menu_at(std::optional<point> at) override;

private:
    struct large_cover : buttons {
        explicit large_cover(now_playing& n) : buttons(1), of(n) {}
        void lay(const rect& r) { place(r), m_buttons[0].at = r; }
        void draw(painter& p, const paints& c) override;
        void pressed(int) override { of.m_close(); }
        std::wstring words_of(int) const override { return L"Close Now Playing (Esc)"; }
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
    song_scroll m_list;
    transport m_transport;
    waveform m_wave;
};

// The bar over it: closing in the place of Back, the volume, the menu, and Show Queue where it always is.
class now_playing_bar : public composite {
public:
    struct actions {
        std::function<void()> close, menu, show_queue;
    };
    now_playing_bar(const page_tools& t, actions a);
    void changed(change c);
    void place(const rect& area) override;
    void draw_words(painter& p, const paints& c) override;

private:
    struct signs : buttons {
        explicit signs(actions a) : buttons(3), what(std::move(a)) {}
        void place(const rect& area) override;
        void draw(painter& p, const paints& c) override;
        void pressed(int index) override;
        std::wstring words_of(int index) const override { return index == 0 ? L"Close Now Playing (Esc)" : index == 1 ? L"Menu" : L"Queue (Ctrl+Alt+Q)"; }
        const actions what;
    };
    const page_tools& m_tools;
    signs m_signs;
    volume m_volume;
};

} // namespace segno
