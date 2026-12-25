#pragma once

#include "ui/page.h"

namespace segno {

// The song's loudness as bars: what has played, what is to come. It is the seek bar: a click or a drag goes there, and the time
// stands above the bar under the mouse. Until the values have come, and for a song without any, the bars are low and even (FB-UI-03).
//
// UI thread only; belongs to the player bar or to Now Playing.
class waveform : public part {
public:
    enum class look { in_the_bar, on_the_floor };
    waveform(const page_tools& t, look l) : m_tools(t), m_look(l) {}

    void changed(change c);
    void hold(bool on) { m_held = on; } // the last song's stays until this ends
    void rise(); // from nothing, from left to right, in Now Playing
    void leap(int64_t ms); // so far on or back
    int64_t shown_place() const; // where the song is, or where a drag is taking it

    float step(passed t) override;
    void draw(painter& p, const paints& c) override;
    void hover(std::optional<point> at) override { m_pointed = at; }
    bool press(point at, mouse_press c) override;
    void drag(point at) override;
    void release(point at) override;
    void cancel() override { m_drag = {}; }
    int stops() const override { return duration() > 0 ? 1 : 0; }
    bool key(const key_press& k) override;
    spoken told(int stop, int row = -1) const override; // in seconds
    void set(int, double seconds) override { m_tools.segno.seek(static_cast<int64_t>(seconds * 1000)); }

    // The highest value of each of n parts of the song.
    static std::vector<float> in_parts(std::span<const float> values, int n);
    // How high each bar stands now, from 0 to 1. In Now Playing they go over from the last song's to this one's, from left to right.
    std::vector<float> heights() const;

private:
    void ask();
    void ask_ahead(); // the next song's, so that they are there when it begins
    void take(std::vector<float> values);
    void go_over(); // from what is shown now
    int64_t duration() const;
    int64_t place_at(point at) const;
    int bars() const;

    const page_tools& m_tools;
    const look m_look;
    std::string m_song; // whose values these are, or are asked for
    std::vector<float> m_values;
    std::string m_next_song;
    std::vector<float> m_next;
    std::vector<float> m_before; // the heights that the bars come from, in Now Playing
    float m_way = 1;             // how far they are, 0 to 1
    bool m_held = false;
    bool m_unanswered = false, m_back = false; // Segno gave no answer; it is there again since the question
    spring m_grown{0, 9};
    std::optional<point> m_pointed;
    std::optional<int64_t> m_drag;
    std::string m_dragged; // the song that the drag is in
};

} // namespace segno
