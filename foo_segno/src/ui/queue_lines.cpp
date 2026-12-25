#include "ui/queue_lines.h"

#include "ui/facts.h"

#include <optional>
#include <utility>

namespace segno {
namespace {

constexpr size_t block_least = 3;

// Where the songs of one album around this one end.
std::pair<size_t, size_t> run_around(const live& l, size_t row) {
    size_t from = row, to = row + 1;
    while (from > 0 && l.entries[from - 1].album_id == l.entries[row].album_id) --from;
    while (to < l.entries.size() && l.entries[to].album_id == l.entries[row].album_id) ++to;
    return {from, to};
}
bool is_block(std::pair<size_t, size_t> run) { return run.second - run.first >= block_least; }

song_line line_of(const live& l, size_t row, bool single) {
    const auto& e = l.entries[row];
    song_line made{.of = single ? song_line::kind::single : song_line::kind::song, .song_id = e.song_id, .index = row, .missing = e.missing};
    if (!e.song) return made;
    made.number = e.song->track ? std::to_wstring(e.song->track) : L"–";
    made.title = e.song->title;
    made.line = e.song->artist_name;
    made.length = song_length(e.song->duration);
    made.cover = e.song->cover;
    return made;
}

// From all that its songs know: each may lack something. Nothing: they know neither album nor artist.
std::optional<song_line> heading_of(const live& l, std::pair<size_t, size_t> run) {
    song_line made{.of = song_line::kind::album, .song_id = l.entries[run.first].song_id, .index = run.first};
    std::wstring artist, year;
    int64_t length = 0;
    for (size_t i = run.first; i < run.second; ++i) {
        const auto* const s = l.entries[i].song;
        if (!s) continue;
        length += s->duration;
        if (made.title.empty()) made.title = s->album_name;
        if (artist.empty()) artist = s->album_artist.empty() ? s->artist_name : s->album_artist;
        if (year.empty() && s->year) year = std::to_wstring(s->year);
        if (made.cover.id.empty()) made.cover = s->cover;
    }
    if (made.title.empty()) made.title = std::exchange(artist, {});
    if (made.title.empty()) return {};
    made.line = joined({artist, year, long_length(length)});
    return made;
}

} // namespace

std::vector<song_line> queue_lines(const live& l) {
    std::vector<song_line> lines;
    for (size_t i = 0; i < l.entries.size();) {
        const auto run = run_around(l, i);
        if (const auto heading = is_block(run) ? heading_of(l, run) : std::nullopt) lines.push_back(*heading);
        for (; i < run.second; ++i) lines.push_back(line_of(l, i, !is_block(run)));
    }
    return lines;
}

static bool in_list(const live& l) { return l.current >= 0 && l.current < static_cast<int>(l.entries.size()); }

bool album_plays(const live& l) { return in_list(l) && is_block(run_around(l, static_cast<size_t>(l.current))); }

std::pair<size_t, size_t> playing_part(const live& l) {
    if (!in_list(l)) return {0, 0};
    auto part = run_around(l, static_cast<size_t>(l.current));
    if (is_block(part)) return part;
    while (part.first > 0) {
        const auto before = run_around(l, part.first - 1);
        if (is_block(before)) break;
        part.first = before.first;
    }
    while (part.second < l.entries.size()) {
        const auto after = run_around(l, part.second);
        if (is_block(after)) break;
        part.second = after.second;
    }
    return part;
}

std::vector<song_line> part_lines(const live& l, std::pair<size_t, size_t> part) {
    std::vector<song_line> lines;
    const bool block = part.second > part.first && is_block(run_around(l, part.first));
    for (size_t i = part.first; i < part.second; ++i) lines.push_back(line_of(l, i, !block));
    return lines;
}

size_t index_in_gap(const std::vector<service::queue_row>& rows, size_t gap) {
    return gap - static_cast<size_t>(std::ranges::count_if(rows, [&](const auto& r) { return r.index < gap; }));
}

} // namespace segno
