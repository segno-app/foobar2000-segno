#include "segno/starts.h"

#include <algorithm>

namespace segno {

void starts::learn(const songs_update& songs) {
    const std::lock_guard lock(m_lock);
    m_songs.clear();
    for (const auto& s : songs.songs) m_songs.emplace(s.song.id, s);
}

void starts::order(const cue& c, bool fades_in) {
    const std::lock_guard lock(m_lock);
    m_entries.insert_or_assign(c.start, entry{c, fades_in});
    const auto old = [this](const auto& known) { return known.first != m_open; };
    while (m_entries.size() > 16) m_entries.erase(std::ranges::find_if(m_entries, old));
}

void starts::allow(uint64_t current, uint64_t next) {
    const std::lock_guard lock(m_lock);
    m_current = current;
    m_next = next;
    if (current) m_open = current;
    m_changed.notify_all();
}

bool starts::allowed(uint64_t start) const {
    const std::lock_guard lock(m_lock);
    return start && (start == m_current || start == m_next);
}

bool starts::wait(uint64_t start, const std::function<bool()>& given_up) {
    std::unique_lock lock(m_lock);
    const auto may = [&] { return start && (start == m_current || start == m_next); };
    m_changed.wait(lock, [&] { return may() || (start && m_current) || given_up(); });
    return may();
}

void starts::wake() {
    const std::lock_guard lock(m_lock);
    m_changed.notify_all();
}

const starts::entry* starts::get(uint64_t start) const {
    const auto found = m_entries.find(start);
    return found == m_entries.end() ? nullptr : &found->second;
}
starts::entry* starts::get(uint64_t start) { return const_cast<entry*>(std::as_const(*this).get(start)); }

std::optional<starts::facts> starts::find(uint64_t start) const {
    const std::lock_guard lock(m_lock);
    const entry* e = get(start);
    if (!e) return std::nullopt;
    facts f{e->what.song_id, {}, e->what.is_flac, e->what.gain_db, {}};
    if (const auto song = m_songs.find(f.song_id); song != m_songs.end()) {
        f.suffix = song->second.suffix;
        f.song = song->second.song;
    }
    return f;
}

void starts::fade(uint64_t start) {
    const std::lock_guard lock(m_lock);
    if (entry* e = get(start)) e->fades_in = true;
}

bool starts::fades_in(uint64_t start) const {
    const std::lock_guard lock(m_lock);
    const entry* e = get(start);
    return e && e->fades_in;
}

void starts::ended_badly(uint64_t start, fate f) {
    const std::lock_guard lock(m_lock);
    // A decoder that gets no more bytes also takes them for damaged: the first reason counts.
    if (entry* e = get(start); e && e->fate == fate::fine) e->fate = f;
}

void starts::gave_sound(uint64_t start) {
    const std::lock_guard lock(m_lock);
    if (entry* e = get(start)) e->gave_sound = true;
}

starts::fate starts::fate_of(uint64_t start) const {
    const std::lock_guard lock(m_lock);
    const entry* e = get(start);
    return e ? e->fate : fate::fine;
}

bool starts::has_given_sound(uint64_t start) const {
    const std::lock_guard lock(m_lock);
    const entry* e = get(start);
    return e && e->gave_sound;
}

void starts::finished(uint64_t start, bool is) {
    const std::lock_guard lock(m_lock);
    if (entry* e = get(start)) e->finished = is;
}

bool starts::has_finished(uint64_t start) const {
    const std::lock_guard lock(m_lock);
    const entry* e = get(start);
    return e && e->finished;
}

void starts::reads(uint64_t start, bool begins) {
    const std::lock_guard lock(m_lock);
    if (entry* e = get(start)) e->reading_since = begins ? std::optional(clock::now()) : std::nullopt;
}

std::chrono::milliseconds starts::waits_for(uint64_t start, clock::time_point now) const {
    const std::lock_guard lock(m_lock);
    const entry* e = get(start);
    if (!e || !e->reading_since) return {};
    return std::chrono::duration_cast<std::chrono::milliseconds>(now - *e->reading_since);
}

std::string file_type(const starts::facts& song, std::span<const std::byte> first_bytes) {
    if (!song.suffix.empty()) return song.suffix;
    if (song.is_flac) return "flac";
    const std::string_view bytes(reinterpret_cast<const char*>(first_bytes.data()), first_bytes.size());
    const auto stands_at = [&](size_t place, std::string_view mark) {
        return bytes.size() >= place + mark.size() && bytes.substr(place, mark.size()) == mark;
    };
    if (stands_at(0, "fLaC")) return "flac";
    if (stands_at(0, "OggS")) return bytes.find("OpusHead") != bytes.npos ? "opus" : "ogg";
    if (stands_at(4, "ftyp")) return "m4a";
    if (stands_at(0, "RIFF") && stands_at(8, "WAVE")) return "wav";
    if (stands_at(0, "FORM") && stands_at(8, "AIF")) return "aiff";
    if (stands_at(0, "wvpk")) return "wv";
    if (stands_at(0, "MAC ")) return "ape";
    // AAC in ADTS frames: twelve bits set and then layer 0, which MP3 never has.
    if (bytes.size() > 1 && first_bytes[0] == std::byte{0xFF} && (first_bytes[1] & std::byte{0xF6}) == std::byte{0xF0}) return "aac";
    return "mp3";
}

} // namespace segno
