#pragma once

#include "ui/menu.h"
#include "ui/page.h"
#include "ui/song_list.h"

#include <span>

namespace segno {

// The menu of each kind of music, the same wherever it stands (design guide §6 and §8, FB-UI-05). Left out is what leads to the page that
// is open already, and what a click does.
menu album_menu(const page_tools& t, const album& a, bool to_artist = true, std::span<const song> songs = {});
menu playing_menu(const page_tools& t); // the playing song's album, where a click does not lead to it; without Rating when the song stands alone (FB-UI-10)
menu artist_menu(const page_tools& t, const artist& a);
menu playlist_menu(const page_tools& t, const playlist& l); // of the user's own one also Delete (REQ-BRW-12)
// Beside Play on their pages: the ways to play but the one that Play has.
menu album_ways(const page_tools& t, const album& a);
menu playlist_ways(const page_tools& t, const playlist& l);
menu artist_ways(const page_tools& t, const artist& a);
// Songs outside of the queue. play: the one of them that was clicked.
menu song_menu(const page_tools& t, const std::vector<const song*>& songs, std::function<void()> play, bool to_album);
menu main_menu(const page_tools& t); // of the button with three lines, on every screen: foobar2000's commands, and Sign out
menu queue_menu(const page_tools& t, const song_list& list, size_t line);

} // namespace segno
