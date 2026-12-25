#pragma once

#include "ui/flyout.h"
#include "ui/page.h"

namespace segno {

// How much room the name of the DJ that plays takes beside the sign on its button, or 0.
float dj_words(const page_tools& t);
void draw_dj(painter& p, enum dj::sign s, point middle, const colour& c);

// The rows of the DJ menu (design guide §6). The DJs are asked for whenever it opens; until the answer comes it shows those of the last
// time. UI thread only; the frame owns the one there is.
class dj_list {
public:
    explicit dj_list(const page_tools& t) : m_tools(t) {}
    static flyout_look look();
    void load(service::life l, std::function<void()> changed);
    flyout_content content() const;

private:
    const page_tools& m_tools;
    std::vector<dj> m_all;
    bool m_failed = false;
};

} // namespace segno
