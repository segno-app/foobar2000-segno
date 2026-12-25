#include "segno/words.h"

#include <algorithm>
#include <array>

namespace segno::words {
namespace {

std::wstring quoted(std::wstring_view name, std::wstring_view rest) {
    return L"“" + std::wstring(name) + L"” " + std::wstring(rest);
}

std::wstring_view refusal(std::string_view reason) {
    if (reason == "emptyQueue") return L"There is nothing to play";
    if (reason == "endOfQueue") return L"This is the last song of the queue";
    if (reason == "nothingToPlay") return L"The DJ found nothing to play";
    if (reason == "noPlayer") return L"No device can play now";
    if (reason == "deviceOffline") return L"This device is offline";
    if (reason == "singleRelease") return L"There is only one album by this artist";
    if (reason == "notFound") return gone;
    if (reason == "queueChanged") return L"The queue changed meanwhile";
    if (reason == "notReady") return L"Segno is not ready yet";
    return refused;
}

} // namespace

std::wstring notice(std::string_view notice, std::wstring_view about, std::string_view reason) {
    if (notice == "didNotRespond") return quoted(about, L"did not respond");
    if (notice == "couldNot") {
        if (reason == "song_unavailable") return quoted(about, L"could not play this song");
        if (reason == "offline" || reason == "device_offline" || reason == "no_answer") return quoted(about, L"is offline");
        return quoted(about, L"could not do that");
    }
    if (notice == "noAnswer") return std::wstring(no_answer);
    if (notice == "refused") return std::wstring(refusal(reason));
    if (notice == "queueChanged") return L"The queue changed meanwhile, so nothing was done";
    if (notice == "notAdded") {
        if (reason == "gone") return std::wstring(gone);
        if (reason == "failed") return L"Segno gave an answer that the app does not understand";
        if (reason == "empty") return L"There are no songs in it";
        return std::wstring(no_answer);
    }
    if (notice == "nothingToPlay") return L"None of these songs is in the library any more";
    if (notice == "didNotStart") return L"The song did not start";
    if (notice == "brokeOff") return L"The connection broke off, so the music is paused";
    if (notice == "unplayable") return L"This song cannot be played";
    if (notice == "noOutput") return L"There is no sound output, so the music is paused";
    if (notice == "skipped") return quoted(about, L"cannot be played, so it was skipped");
    if (notice == "notRated") return L"The rating could not be saved";
    if (notice == "internal") return L"Something went wrong. The details are in the log";
    return {}; // "disliked" does not say which DJ, and a new one has no words yet
}

std::wstring versions(std::string_view versions) {
    if (versions == "appTooOld") return L"This app is too old for your Segno server. Update this app.";
    if (versions == "serverTooOld") return L"Your Segno server is too old for this app. Update Segno on your server.";
    return {};
}

std::wstring account(const std::wstring& user, const std::wstring& server) {
    return user.empty() || server.empty() ? user + server : user + L" on " + server;
}
std::wstring sign_out(const std::wstring& account) {
    return account.empty() ? L"Sign Out of Segno" : L"Sign Out of Segno (" + account + L")";
}

std::wstring disliked(const std::wstring& album, const std::wstring& dj) {
    return quoted(album, L"will not play on " + (dj.empty() ? std::wstring(L"this DJ") : dj) + L" again");
}
std::wstring may_play_again(const std::wstring& album, const std::wstring& dj) {
    return quoted(album, L"may play on " + (dj.empty() ? std::wstring(L"this DJ") : dj) + L" again");
}

std::wstring month(int month) {
    static constexpr std::array<std::wstring_view, 12> names{L"January", L"February", L"March",     L"April",   L"May",      L"June",
                                                             L"July",    L"August",   L"September", L"October", L"November", L"December"};
    return std::wstring(names[static_cast<size_t>(std::clamp(month, 1, 12) - 1)]);
}

std::wstring earlier_in(int month) { return L"Earlier in " + words::month(month); }

} // namespace segno::words
