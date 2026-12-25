#include "ui/facts.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <array>

namespace segno {
namespace {

constexpr std::array months{L"January", L"February", L"March", L"April", L"May", L"June", L"July", L"August", L"September", L"October", L"November", L"December"};

std::tm day_of(std::time_t t) {
    std::tm d{};
    localtime_s(&d, &t);
    return d;
}

std::wstring minutes_and_seconds(int64_t seconds) {
    const auto rest = std::to_wstring(seconds % 60);
    return std::to_wstring(seconds / 60) + (rest.size() < 2 ? L":0" : L":") + rest;
}

} // namespace

std::wstring song_length(int64_t ms) { return minutes_and_seconds((ms + 500) / 1000); }
std::wstring place_in_song(int64_t ms) { return minutes_and_seconds(ms / 1000); }

std::wstring long_length(int64_t ms) {
    const int64_t minutes = (ms + 30000) / 60000;
    if (minutes < 60) return std::to_wstring(minutes) + L"m";
    return std::to_wstring(minutes / 60) + L"h " + std::to_wstring(minutes % 60) + L"m";
}

std::wstring number_of(int n) {
    std::wstring all = std::to_wstring(n);
    for (auto i = std::ssize(all) - 3; i > (n < 0 ? 1 : 0); i -= 3) all.insert(static_cast<size_t>(i), 1, L',');
    return all;
}

std::wstring count_of(int n, const wchar_t* one) { return number_of(n) + L" " + one + (n == 1 ? L"" : L"s"); }

std::wstring month(int64_t when) {
    const std::tm d = day_of(when / 1000);
    return std::wstring(months[d.tm_mon]).substr(0, 3) + L" " + std::to_wstring(1900 + d.tm_year);
}

std::wstring gone_by(int64_t when, std::time_t now, bool finer) {
    const std::time_t then = when / 1000;
    std::tm a = day_of(then), b = day_of(now);
    const std::tm day = a;
    // Whole days between the two, by the calendar: at noon no change of the clock matters.
    a.tm_hour = b.tm_hour = 12;
    a.tm_min = b.tm_min = a.tm_sec = b.tm_sec = 0;
    const auto days = static_cast<int>((std::mktime(&b) - std::mktime(&a) + 43200) / 86400);
    if (days <= 0 && finer) {
        const auto minutes = static_cast<int>(std::max<std::time_t>(0, now - then) / 60);
        if (minutes < 1) return L"now";
        if (minutes == 1) return L"a minute ago";
        if (minutes < 60) return count_of(minutes, L"minute") + L" ago";
        const int hours = minutes / 60;
        return hours == 1 ? L"an hour ago" : count_of(hours, L"hour") + L" ago";
    }
    if (days <= 0) return L"today";
    if (days == 1) return L"yesterday";
    if (days < 7) return std::to_wstring(days) + L" days ago";
    if (days < 14) return L"a week ago";
    if (days < 30) return std::to_wstring(days / 7) + L" weeks ago";
    const std::wstring in = std::wstring(L"in ") + months[day.tm_mon];
    return day.tm_year == b.tm_year ? in : in + L" " + std::to_wstring(1900 + day.tm_year);
}

int year_of(const album& a) { return a.original_year ? a.original_year : a.year; }

std::wstring album_line(const album& a) {
    return joined({year_of(a) ? std::to_wstring(year_of(a)) : L"", a.media, a.edition, a.song_count ? count_of(a.song_count, L"song") : L"",
        a.duration ? long_length(a.duration) : L""});
}

std::wstring without_ends(const std::wstring& typed) {
    const auto from = typed.find_first_not_of(L" \t"), to = typed.find_last_not_of(L" \t");
    return from == std::wstring::npos ? L"" : typed.substr(from, to - from + 1);
}

std::wstring fold_letters(std::wstring_view text) {
    if (text.empty()) return {};
    const int n = static_cast<int>(text.size());
    const int low_len = LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, text.data(), n, nullptr, 0, nullptr, nullptr, 0);
    std::wstring lowered(static_cast<size_t>(std::max(0, low_len)), L'\0');
    if (low_len > 0) LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, text.data(), n, lowered.data(), low_len, nullptr, nullptr, 0);
    const int dec_len = FoldStringW(MAP_COMPOSITE, lowered.data(), static_cast<int>(lowered.size()), nullptr, 0);
    std::wstring decomposed(static_cast<size_t>(std::max(0, dec_len)), L'\0');
    if (dec_len > 0) FoldStringW(MAP_COMPOSITE, lowered.data(), static_cast<int>(lowered.size()), decomposed.data(), dec_len);
    std::vector<WORD> types(decomposed.size());
    if (!decomposed.empty()) GetStringTypeW(CT_CTYPE3, decomposed.data(), static_cast<int>(decomposed.size()), types.data());
    std::wstring out;
    out.reserve(decomposed.size());
    for (size_t i = 0; i < decomposed.size(); ++i) {
        if ((types[i] & C3_NONSPACING) && !(types[i] & C3_ALPHA)) continue;
        switch (decomposed[i]) {
        case L'\x00F8': out += L'o'; break;  // ø
        case L'\x00E6': out += L"ae"; break; // æ
        case L'\x0153': out += L"oe"; break; // œ
        case L'\x0142': out += L'l'; break;  // ł
        case L'\x0111': out += L'd'; break;  // đ
        case L'\x00F0': out += L'd'; break;  // ð
        case L'\x00FE': out += L"th"; break; // þ
        case L'\x00DF': out += L"ss"; break; // ß
        case L'\x0131': out += L'i'; break;  // ı
        default: out += decomposed[i]; break;
        }
    }
    return out;
}

std::wstring joined(std::initializer_list<std::wstring> facts) {
    std::wstring all;
    for (const auto& f : facts) {
        if (f.empty()) continue;
        if (!all.empty()) all += L" · ";
        all += f;
    }
    return all;
}

std::wstring aloud(std::wstring facts) {
    for (size_t at; (at = facts.find(L" · ")) != std::wstring::npos;) facts.replace(at, 3, L", ");
    return facts;
}

} // namespace segno
