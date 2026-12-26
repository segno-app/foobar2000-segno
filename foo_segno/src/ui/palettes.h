#pragma once

#include "look/colours.h"
#include "ui/page.h"

#include <map>

namespace segno {

// The colours of covers, each worked out once: so a page that was open before has them from its first moment.
//
// UI thread only; belongs to the frame.
class palettes {
public:
    palettes(const page_tools& t, std::function<void()> came) : m_tools(t), m_came(std::move(came)) {}
    struct answer_for {
        bool answered = false;
        std::optional<cover_palette> colours; // none: the cover has not come, or there is none
    };
    const answer_for& of(const cover_id& cover); // asks when it has to
    void learn(const cover_id& cover, const std::optional<window_colors>& colors); // when a payload already brought them
    void try_again(); // what could not be had
    void forget_failed(const cover_id& cover); // the same for this one, when it is needed

private:
    const page_tools& m_tools;
    const std::function<void()> m_came;
    std::map<std::string, answer_for> m_all{{"", {true, {}}}};
};

} // namespace segno
