#pragma once

#include "segno/model.h"

#include <ctime>

// Times, lengths and lines of facts as words (design guide §8).
namespace segno {

std::wstring song_length(int64_t ms);       // 4:05
std::wstring place_in_song(int64_t ms);     // the same, but never ahead of the sound
std::wstring long_length(int64_t ms);       // 42m, 1h 18m
std::wstring number_of(int n);                    // 1,234
std::wstring count_of(int n, const wchar_t* one); // 1 song, 11 songs
std::wstring month(int64_t when);           // Nov 2026
std::wstring gone_by(int64_t when, std::time_t now, bool finer = false); // 3 days ago, in March; finer: 5 minutes ago instead of today
int year_of(const album& a);                // of its first release
std::wstring album_line(const album& a);    // 2024 · CD · 11 songs · 51m
std::wstring without_ends(const std::wstring& typed); // the spaces before and after it
std::wstring fold_letters(std::wstring_view text);    // lower case without accents, for filtering artists
// With " · " between those that are not empty.
std::wstring joined(std::initializer_list<std::wstring> facts);
std::wstring aloud(std::wstring facts); // for a screen reader: with commas instead

} // namespace segno
