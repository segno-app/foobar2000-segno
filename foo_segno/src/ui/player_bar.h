#pragma once

#include "ui/music_handle.h"
#include "ui/output.h"
#include "ui/cover_picture.h"
#include "ui/transport.h"
#include "ui/waveform.h"

#include <functional>

namespace segno {

float until_next_second(const live& l, int64_t place); // when the time beside the waveform changes; never while nothing plays

// The bar at the foot of every page: the song on a tile in its cover's colours, which opens Now Playing, the buttons, the waveform, and
// where it plays (REQ-QUE-06, FB-UI-03).
class player_bar : public composite {
public:
    player_bar(const page_tools& t, std::function<void()> open_now_playing, std::function<void(const rect&)> open_play_on);
    void changed(change c);

    std::wstring name() const override { return L"Player"; }
    void place(const rect& area) override;
    float step(passed t) override;
    void draw_words(painter& p, const paints& c) override;
    point cover() const { return centre(m_cover_place); }

private:
    struct song : music_handle {
        explicit song(player_bar& b) : music_handle(b.m_tools, 1, [&b] { return dragged_playing(b.m_tools.segno.live()); }), of(b) {}
        void lay(); // as wide as its words
        void draw(painter& p, const paints& c) override;
        void pressed(int) override { of.m_open(); }
        // Only over the cover: beside it a cut title has its own.
        void hover(std::optional<point> at) override { buttons::hover(at), on_cover = at && inside(of.m_cover_place, *at); }
        menu menu_at(std::optional<point>) override;
        hint tip() const override { return on_cover ? hint{L"Show Now Playing (Ctrl+Alt+N)", of.m_cover_place} : hint{}; }
        std::wstring name_of(int) const override; // with the song
        std::wstring keys_of(int) const override { return L"Ctrl+Alt+N"; }
        std::wstring second_line() const;
        player_bar& of;
        bool on_cover = false;
    };
    const page_tools& m_tools;
    const std::function<void()> m_open;
    bool m_narrow = false;
    float m_most = 0; // how wide the tile can be
    rect m_cover_place{}, m_gone{}, m_all{}; // the times: of what has gone, of the whole song
    song m_song;
    steady_cover m_cover;
    transport m_transport;
    waveform m_wave;
    output m_output;
};

} // namespace segno
