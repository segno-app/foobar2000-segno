#pragma once

#include "ui/buttons.h"
#include "ui/page.h"
#include "ui/volume.h"

#include <functional>

namespace segno {

// Where the music plays: Play On and this computer's volume, or in the place of both the other device that has it (REQ-QUE-06). In the
// player bar and in Now Playing's row.
class output : public composite {
public:
    // The button that was pressed: Play On opens at it.
    output(const page_tools& t, std::function<void(const rect&)> open);
    void changed(change c);
    struct measures {
        float volume;           // how long it is
        float speaker, play_on; // from there back to the middle of the speaker, and of Play On
        float button;           // how large Play On is
    };
    void lay(float right, float middle, const measures& m);
    void draw_words(painter& p, const paints& c) override;

private:
    struct device_button : buttons {
        explicit device_button(output& o) : buttons(1), of(o) {}
        void lay(const rect& r) { place(r), m_buttons[0].at = r; }
        void draw(painter& p, const paints& c) override;
        void pressed(int) override { of.m_open(area()); }
        std::wstring words_of(int) const override;
        output& of;
    };
    const page_tools& m_tools;
    const std::function<void(const rect&)> m_open;
    float m_right = 0, m_middle = 0;
    measures m_measures{};
    device_button m_device;
    volume m_volume;
};

// What stands in Play On.
struct flyout_look;
struct flyout_content;
flyout_look devices_look();
flyout_content devices_of(service& s);

// In the place of the artist while the music is on its way to a device, or after one was lost; else empty. brief: without the place.
std::wstring news_of_device(const live& l, int64_t place, bool brief = false);

} // namespace segno
