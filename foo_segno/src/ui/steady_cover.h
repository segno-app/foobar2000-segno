#pragma once

#include "ui/pictures.h"

namespace segno {

// A cover in one place that changes with the music: the one before stays until the next is there, which then fades in over it
// (REQ-BRW-11). UI thread only; a member of what draws it.
class steady_cover {
public:
    void draw(painter& p, const paints& c, const rect& r, pictures& covers, const cover_id& now);

private:
    cover_id m_shown, m_before;
};

} // namespace segno
