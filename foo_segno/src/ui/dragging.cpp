#include "ui/dragging.h"

#include "look/measures.h"
#include "ui/facts.h"
#include "ui/page.h"
#include "ui/tiles.h"

#include <cmath>
#include <utility>

namespace segno {

using namespace measure;

dragged dragged_album(const album& a) { return {.of = service::album_id{a.id}, .title = a.name, .cover = a.cover}; }
std::optional<dragged> dragged_playing(const live& l) {
    return l.now ? std::optional(dragged{.of = service::album_id{l.now->album_id}, .title = l.now->album, .cover = l.now->cover}) : std::nullopt;
}
dragged dragged_artist(const artist& a) { return {.of = service::artist_id{a.id}, .title = a.name, .cover = a.cover, .round = true}; }
dragged dragged_playlist(const playlist& l) {
    return {.of = service::playlist_id{l.id}, .title = l.name, .cover = l.cover.id.empty() && !l.mosaic.empty() ? l.mosaic.front() : l.cover};
}

dragged dragged_songs(const std::vector<const song*>& songs) {
    service::song_ids ids;
    for (const song* s : songs) ids.ids.push_back(s->id);
    return {.of = ids, .title = songs.size() == 1 ? songs.front()->title : count_of(static_cast<int>(songs.size()), L"song"), .cover = songs.empty() ? cover_id{} : songs.front()->cover};
}

bool drag_start::drag(point at, const page_tools& t) {
    if (!m_what || std::hypot(at.x - m_from.x, at.y - m_from.y) < drag_least) return false;
    t.drag(*std::exchange(m_what, std::nullopt));
    return true;
}

void draw_dragged(painter& p, const paints& c, pictures& covers, const dragged& what, point at, const rect& panel) {
    const float words = std::min(drag_words, std::ceil(p.text_width(type::strong, what.title)));
    const float wide = 3 * drag_side + drag_cover + words, high = drag_cover + 2 * drag_side;
    const rect r = segno::at(std::min(at.x + drag_right, panel.right - wide), std::min(at.y + drag_down, panel.bottom - high), wide, high);
    p.box(r, corner, c.over);
    p.edge(r, corner, p.hairline(), c.over_edge);
    const rect cover = segno::at(r.left + drag_side, r.top + drag_side, drag_cover, drag_cover);
    if (what.round) draw_round(p, c, cover, covers, what.cover);
    else draw_picture(p, c, cover, covers, what.cover);
    p.text(type::strong, what.title, {cover.right + drag_side, r.top, r.right, r.bottom}, c.ink);
}

} // namespace segno
