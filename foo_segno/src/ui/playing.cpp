#include "ui/playing.h"

namespace segno {

wchar_t playing_sign(const live& l) {
    constexpr wchar_t speaker_waves = 0xE995, speaker = 0xE992, other_device = 0xE7F5;
    return !l.elsewhere.empty() ? other_device : l.state == live::state::playing ? speaker_waves : speaker;
}

bool is_playing_album(const live& l, std::string_view album_id) { return l.now && !album_id.empty() && l.now->album_id == album_id; }

int left_in(const album& a) { return a.progress == progress::unfinished && a.resume ? a.resume->index + 1 : 0; }

std::wstring play_word(const live& l, std::string_view album_id, int song) {
    if (is_playing_album(l, album_id)) return l.state == live::state::playing ? L"Pause" : L"Resume";
    return song ? L"Resume song " + std::to_wstring(song) : L"Play";
}

void play_or_go_on(service& s, const album& a) {
    if (is_playing_album(s.live(), a.id)) s.press(s.live().state == live::state::playing ? service::button::pause : service::button::play);
    else if (left_in(a)) s.play(service::album_id{a.id}, static_cast<size_t>(a.resume->index), a.resume->ms);
    else s.play(service::album_id{a.id});
}

} // namespace segno
