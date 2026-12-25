#pragma once

#include "look/colours.h"
#include "segno/service.h"

#include <optional>
#include <string_view>

// What the live queue means for an album somewhere on a page, decided in one place (design guide §5).
namespace segno {

// The device that has the music when it is not this computer, also one that Segno has lost (REQ-CON-09).
struct other_device {
    std::wstring name;
    device_kind kind;
    bool plays, offline;
};
std::optional<other_device> device_of(const live& l);
wchar_t device_sign(device_kind kind);

wchar_t playing_sign(const live& l);                       // of the song that plays or is paused
const colour& playing_ink(const live& l, const paints& c); // of that sign beside words: another device's is quieter
std::wstring playing_words(const live& l);                 // the same for a screen reader: Playing, Paused on Pixel 9
const live::entry* next_in(const live& l);                 // what comes after the song that plays; null: nothing
bool is_playing_album(const live& l, std::string_view album_id); // plays or is paused in the live queue
int left_in(const album& a);                               // the song, from 1, where Play goes on in an unfinished album; else 0
std::wstring word_of_live(const live& l);                  // what Play does with it: Pause, Resume
void go_on(service& s);                                    // and that
std::wstring play_word(const live& l, std::string_view album_id, int left_in); // Play, Pause, Resume, Resume song 4
void play_or_go_on(service& s, const album& a);            // what that word says
bool is_playing_playlist(const live& l, std::string_view id); // the live queue was started from it
std::wstring play_word(const live& l, const playlist& of);
void play_or_go_on(service& s, const playlist& of);
bool is_playing_artist(const live& l, std::string_view id); // the song that plays or is paused is theirs
std::wstring play_word(const live& l, const artist& of);
void play_or_go_on(service& s, const artist& of);
void start(service& s, const album& a);                    // the same for an album that is not in the queue
void shuffle(service& s, const service::music& of, int songs); // from any song on, and the rest in Segno's own order
album album_of(const song& s);                             // what is known of it before its page has come

} // namespace segno
