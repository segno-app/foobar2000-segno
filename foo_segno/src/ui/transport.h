#pragma once

#include "ui/buttons.h"
#include "ui/page.h"

namespace segno {

// Shuffle, Previous, Play, Next and Repeat, for the player bar and for Now Playing (design guide §11). While a DJ plays, Dislike and Skip
// Album stand in the places of Shuffle and Repeat (REQ-QUE-07).
class transport : public buttons {
public:
    struct look {
        float play, play_sign; // the disc and its sign
        float sign, sign_quiet; // Previous and Next; Shuffle and Repeat
        float button;           // the places of all but Play
        bool own_look = false;  // Now Playing: Play grows under the mouse, and an option that is on has a dot
    };
    transport(const page_tools& t, look l);
    // Where the middle of each stands.
    void lay(const rect& area, float play_x, float inner, float outer);
    void skip(bool on); // Next or Previous, when it can be used
    void follow(); // the live queue has changed, or whether a DJ goes on

    float step(passed t) override;
    void draw(painter& p, const paints& c) override;
    bool key(const key_press& k) override;
    spoken told(int stop, int row = -1) const override;

private:
    enum { shuffle, previous, play, next, repeat };
    void pressed(int index) override;
    std::wstring words_of(int index) const override;
    std::wstring keys_of(int index) const override;
    std::wstring name_of(int index) const override;
    const page_tools& m_tools;
    const look m_look;
    spring m_pause; // 1: Play has the sign of Pause
};

} // namespace segno
