#include "ui/playing.h"

#include <random>

namespace segno {

std::optional<other_device> device_of(const live& l) {
    if (l.lost) return other_device{l.lost->name, l.lost->kind, false, true};
    if (l.elsewhere.empty()) return std::nullopt;
    return other_device{l.elsewhere, l.elsewhere_kind, l.state == live::state::playing, false};
}

wchar_t device_sign(device_kind kind) {
    switch (kind) {
    case device_kind::phone: return 0xE8EA;
    case device_kind::tablet: return 0xE70A;
    case device_kind::laptop: return 0xE7F8;
    case device_kind::desktop: return 0xE7F4;
    case device_kind::car: return 0xE804;
    case device_kind::web: return 0xE774;
    default: return 0xE7F5; // loudspeakers
    }
}

wchar_t playing_sign(const live& l) {
    constexpr wchar_t speaker_waves = 0xE995, speaker = 0xE992;
    if (const auto device = device_of(l)) return device_sign(device->kind);
    return l.state == live::state::playing ? speaker_waves : speaker;
}

const colour& playing_ink(const live& l, const paints& c) { return device_of(l) ? c.ink_secondary : c.accent; }

std::wstring playing_words(const live& l) {
    const auto device = device_of(l);
    if (device && device->offline) return L"Paused, " + device->name + L" is offline";
    const std::wstring words = l.state == live::state::playing ? L"Playing" : L"Paused";
    return device ? words + L" on " + device->name : words;
}

const live::entry* next_in(const live& l) {
    const auto next = static_cast<size_t>(l.current + 1);
    return l.current >= 0 && next < l.entries.size() ? &l.entries[next] : nullptr;
}

bool is_playing_album(const live& l, std::string_view album_id) { return l.now && !album_id.empty() && l.now->album_id == album_id; }

bool is_playing_playlist(const live& l, std::string_view id) { return l.now && !id.empty() && l.playlist_id == id; }

int left_in(const album& a) { return a.progress == progress::unfinished && a.resume ? a.resume->index + 1 : 0; }

std::wstring word_of_live(const live& l) { return l.state == live::state::playing ? L"Pause" : L"Resume"; }

std::wstring play_word(const live& l, std::string_view album_id, int song) {
    if (is_playing_album(l, album_id)) return word_of_live(l);
    return song ? L"Resume song " + std::to_wstring(song) : L"Play";
}
std::wstring play_word(const live& l, const playlist& of) { return is_playing_playlist(l, of.id) ? word_of_live(l) : L"Play"; }

void go_on(service& s) { s.press(s.live().state == live::state::playing ? service::button::pause : service::button::play); }

void play_or_go_on(service& s, const album& a) {
    if (is_playing_album(s.live(), a.id)) go_on(s);
    else start(s, a);
}

void play_or_go_on(service& s, const playlist& of) {
    if (is_playing_playlist(s.live(), of.id)) go_on(s);
    else s.play(service::playlist_id{of.id});
}

bool is_playing_artist(const live& l, std::string_view id) { return l.now && !id.empty() && l.now->artist_id == id; }

std::wstring play_word(const live& l, const artist& of) { return is_playing_artist(l, of.id) ? word_of_live(l) : L"Play"; }

void play_or_go_on(service& s, const artist& of) {
    if (is_playing_artist(s.live(), of.id)) go_on(s);
    else s.play_artist(of.id, service::artist_order::discography, false);
}

void start(service& s, const album& a) {
    if (left_in(a)) s.play(service::album_id{a.id}, static_cast<size_t>(a.resume->index), a.resume->ms);
    else s.play(service::album_id{a.id});
}

void shuffle(service& s, const service::music& of, int songs) {
    static std::minstd_rand random{std::random_device{}()};
    s.play(of, random() % static_cast<unsigned>(std::max(1, songs)));
    s.shuffle(true);
}

album album_of(const song& s) {
    return {.id = s.album_id, .name = s.album_name, .artist_name = s.album_artist.empty() ? s.artist_name : s.album_artist, .year = s.year, .cover = s.cover};
}

} // namespace segno
