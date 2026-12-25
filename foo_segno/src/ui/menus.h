#pragma once

#include "ui/menu.h"
#include "ui/page.h"
#include "ui/song_list.h"

namespace segno {

// The menu of each kind of music, the same wherever it stands (design guide §6 and §8, FB-UI-05). Left out is what leads to the page that
// is open already, and what a click does.
menu album_menu(const page_tools& t, const album& a, bool to_artist = true);
menu playing_menu(const page_tools& t); // the playing song's album, where a click does not lead to it
menu artist_menu(const page_tools& t, const artist& a);
menu playlist_menu(const page_tools& t, const playlist& l);
// Songs outside of the queue. play: the one of them that was clicked.
menu song_menu(const page_tools& t, const std::vector<const song*>& songs, std::function<void()> play, bool to_album);
menu queue_menu(const page_tools& t, const song_list& list, size_t line);
// What a list of the live queue's songs does, beside the page and in Now Playing. It may be made before the list itself.
song_list::actions queue_actions(const page_tools& t, const song_scroll& of);

} // namespace segno
