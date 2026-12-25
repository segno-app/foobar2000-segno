#pragma once

#include "ui/song_list.h"

#include <utility>

namespace segno {

// The live queue as lines: three or more songs of one album in a row stand under its heading, others alone (REQ-QUE-02).
std::vector<song_line> queue_lines(const live& l);

// The song that plays is one of such an album, not one that stands alone: only then is a rating offered (FB-UI-10).
bool album_plays(const live& l);

// The part of the queue that plays, for Now Playing: the songs of the playing album that stand together, or the single ones between
// two albums (REQ-QUE-08). The first one's row, and the one after the last.
std::pair<size_t, size_t> playing_part(const live& l);
std::vector<song_line> part_lines(const live& l, std::pair<size_t, size_t> part);

// Where the first of these rows stands once they are moved into the gap before the row `gap`.
size_t index_in_gap(const std::vector<service::queue_row>& rows, size_t gap);

} // namespace segno
