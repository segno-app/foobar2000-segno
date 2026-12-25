#pragma once

#include "segno/service.h"

#include <string_view>

// What the live queue means for an album somewhere on a page, decided in one place (design guide §5).
namespace segno {

wchar_t playing_sign(const live& l);                       // of the song that plays or is paused
bool is_playing_album(const live& l, std::string_view album_id); // plays or is paused in the live queue
int left_in(const album& a);                               // the song, from 1, where Play goes on in an unfinished album; else 0
std::wstring play_word(const live& l, std::string_view album_id, int left_in); // Play, Pause, Resume, Resume song 4
void play_or_go_on(service& s, const album& a);            // what that word says
void start(service& s, const album& a);                    // the same for an album that is not in the queue
void shuffle(service& s, const service::music& of, int songs); // from any song on, and the rest in Segno's own order
album album_of(const song& s);                             // what is known of it before its page has come

} // namespace segno
