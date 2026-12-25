#pragma once

#include "draw/cover.h"
#include "ui/pictures.h"

#include <vector>

// The picture of a cover (design guide §4), the first of three layers: loading, corners by its size, edge, and the sign for a missing one.
// marked_cover.h is the second, tiles and rows are the third. Places with something of their own, like the strip of an earlier queue,
// and those without marks, like the large cover of a page, use this one alone.
namespace segno {

cover_face face_of(const playlist& l);
cover_face face_of(const artist& a);
cover_face own_face_of(const artist& a, bool known); // on the artist's own page: square (design guide §4). known: Segno has answered

// It fades in when it has just come. False: it is on its way elsewhere, see pictures::stands().
bool draw_picture(painter& p, const paints& c, const rect& r, pictures& covers, const cover_face& face, float corner_of = 0);
// One on its way: like that, but the caller says what its corners are.
void draw_flying(painter& p, const paints& c, const rect& r, float round, pictures& covers, const cover_face& face, float side); // side: how wide it is at the end
// The frame of the keyboard round a cover, at the distance where grown() of it lies.
void draw_cover_focus(painter& p, const paints& c, const rect& r, bool round = false);
constexpr float cover_focus_away = 4;

// A cover in one place that changes with the music: the one before stays until the next is there, which then fades in over it
// (REQ-BRW-11). UI thread only; a member of what draws it.
class steady_cover {
public:
    void draw(painter& p, const paints& c, const rect& r, pictures& covers, const cover_face& now);

private:
    cover_id m_shown, m_before;
};

} // namespace segno
