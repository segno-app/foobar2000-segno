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

bool is_playing_album(const live& l, std::string_view album_id) { return l.now && !album_id.empty() && l.now->album_id == album_id; }

int left_in(const album& a) { return a.progress == progress::unfinished && a.resume ? a.resume->index + 1 : 0; }

std::wstring play_word(const live& l, std::string_view album_id, int song) {
    if (is_playing_album(l, album_id)) return l.state == live::state::playing ? L"Pause" : L"Resume";
    return song ? L"Resume song " + std::to_wstring(song) : L"Play";
}

void play_or_go_on(service& s, const album& a) {
    if (is_playing_album(s.live(), a.id)) s.press(s.live().state == live::state::playing ? service::button::pause : service::button::play);
    else start(s, a);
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
