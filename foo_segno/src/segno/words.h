#pragma once

#include <string>
#include <string_view>

// The words of the Segno desktop apps and their design guide.
namespace segno::words {

// notice, about and reason as in the update "notice". Empty: there is nothing to say.
std::wstring notice(std::string_view notice, std::wstring_view about, std::string_view reason);

std::wstring versions(std::string_view versions); // as in the update "versions". Empty: they fit

std::wstring earlier_in(int month); // 1 to 12
std::wstring month(int month);

// The account's name for the menu: "Ann on Music". Either can be empty.
std::wstring account(const std::wstring& user, const std::wstring& server);
std::wstring sign_out(const std::wstring& account);

inline constexpr const wchar_t* sign_out_title = L"Sign out?";
inline constexpr const wchar_t* sign_out_text = L"Music on this PC stops. You need your password to sign in again.";

// After a dislike, and after its Undo. dj can be empty.
std::wstring disliked(const std::wstring& album, const std::wstring& dj);
std::wstring may_play_again(const std::wstring& album, const std::wstring& dj);

inline constexpr std::wstring_view nothing_to_play_yet = L"Nothing to play yet"; // in place of what a DJ is about
inline constexpr std::wstring_view playlist_changed = L"The playlist has changed. Try again.";
inline constexpr std::wstring_view playlist_not_deleted = L"The playlist could not be deleted";
inline constexpr std::wstring_view no_answer = L"Segno did not answer";
inline constexpr std::wstring_view gone = L"It is no longer in the library";
inline constexpr std::wstring_view refused = L"Segno refused this";
inline constexpr std::wstring_view token_may_be_valid =
    L"Segno did not answer. This PC may still be signed in there: see the devices in Segno.";
inline constexpr std::wstring_view sign_in_not_kept = L"Windows could not store the sign-in, so foobar2000 will ask for it again";

} // namespace segno::words
