#pragma once

#include "ui/song_list.h"

#include <utility>

namespace segno {

// The live queue as lines: three or more songs of one album in a row stand under its heading, others alone (REQ-QUE-02).
std::vector<song_line> queue_lines(const live& l);

// The song that plays is one of such an album, not one that stands alone: only then is a rating offered (FB-UI-10).
bool album_plays(const live& l);

// The whole live queue for Now Playing: a cover row wherever the album changes (or for a song without an album), and a number row
// for the remaining songs of the same album. On a compilation a number row holds its artist in `line`.
std::vector<song_line> playing_lines(const live& l);

// Where the first of these rows stands once they are moved into the gap before the row `gap`.
size_t index_in_gap(const std::vector<service::queue_row>& rows, size_t gap);

} // namespace segno
