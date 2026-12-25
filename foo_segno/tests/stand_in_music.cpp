#include "stand_in.h"

#include <array>

using namespace segno;

namespace {

struct sketch {
    const char* cover;
    const wchar_t *name, *artist;
    int rating, heard; // per cent
    int year, accent;
};
constexpr std::array sketches = std::to_array<sketch>({
    {"light", L"Paper Garden", L"Odalys Finch", 4, 0, 2025, 0}, {"11", L"Blue Blocks", L"Tessel", 0, 0, 2019, 0},
    {"17", L"Amber Range", L"Corin Vale", 5, 0, 2021, 1}, {"15", L"Soft Collisions", L"Neve Arbour", 0, 45, 2022, 0},
    {"06", L"Reed Music", L"Orrin Tam", 0, 0, 2018, 2}, {"21", L"Spruce Hour", L"Lanternfold", 4, 0, 2020, 2},
    {"03", L"Quarter Turns", L"Tessel", 3, 0, 2017, 1}, {"12", L"Orbit Practice", L"Mave Ostrow", 0, 70, 2024, 0},
    {"05", L"Fire Season", L"Lanternfold", 0, 0, 2023, 1}, {"09", L"Cold Harbour", L"Corin Vale", 4, 0, 2016, 0},
    {"19", L"Red Notice", L"Tessel", 0, 0, 2024, 1}, {"23", L"Night Swim", L"Neve Arbour", 5, 25, 2023, 0},
    {"14", L"Rose Static", L"Orrin Tam", 0, 0, 2021, 1}, {"00", L"Harbour Sun", L"Vesper Mill", 4, 0, 2015, 1},
    {"01", L"Pink Massif", L"Corin Vale", 0, 0, 2022, 1}, {"10", L"Contour", L"Isobar Club", 0, 60, 2020, 0},
    {"04", L"Spirograph", L"Mave Ostrow", 3, 0, 2019, 1}, {"13", L"Wine Forest", L"Lanternfold", 0, 0, 2018, 1},
    {"22", L"Green Signal", L"Orrin Tam", 5, 0, 2024, 2}, {"08", L"White Night", L"Vesper Mill", 0, 0, 2017, 0},
    {"02", L"Heartland Map", L"Isobar Club", 4, 0, 2023, 2}, {"20", L"Zero Orbit", L"Mave Ostrow", 0, 0, 2025, 0},
    {"16", L"Paper Moon Bay", L"Vesper Mill", 0, 35, 2016, 0}, {"07", L"Smoke Study", L"Neve Arbour", 0, 0, 2015, 0},
    {"green", L"Terraces", L"Field & Ferro", 4, 0, 2024, 2}, {"red", L"The Long Red Hour", L"Halcyon Rook", 5, 0, 2025, 1},
    {"18", L"Gold Isobars", L"Isobar Club", 0, 0, 2021, 1},
});
// As Segno would serve them. The first is its own fallback.
constexpr accent accents[] = {{0x47949C, 0x68BEC7, 0xFFFFFF, 0x3A7B82}, {0xC9573A, 0xF0957B, 0xFFFFFF, 0xA8432C}, {0x5C9A6E, 0x8CC79B, 0xFFFFFF, 0x47805A}};

struct line {
    const wchar_t* title;
    int minutes, seconds;
};
const std::vector<line> red{{L"Salt Road", 4, 12}, {L"The Long Red Hour", 5, 38}, {L"Halfway Lamp", 3, 27}, {L"Copper Sky", 4, 52}, {L"Dune Radio", 3, 59},
    {L"Nobody’s Weather", 6, 4}, {L"Slow Ember", 4, 41}, {L"Glass Caravan", 3, 16}, {L"Low Sun", 5, 9}, {L"Night Falls Sideways", 7, 22}};
const std::vector<line> light{{L"Seedlings", 3, 10}, {L"First Warm Day", 4, 6}, {L"Scissors", 2, 48}, {L"Red, Then Pink", 3, 52}, {L"The Neighbour’s Bees", 5, 1},
    {L"Watering Can Waltz", 3, 33}, {L"Pressed Between Pages", 4, 27}, {L"Paper Garden", 6, 15}, {L"Frost Warning", 2, 59}};
const std::vector<line> green{{L"Waterline", 3, 48}, {L"First Terrace", 5, 14}, {L"Goat Path", 2, 56}, {L"Rain Ledger", 4, 33}, {L"Stone by Stone", 6, 21},
    {L"Mist, Lifting", 3, 5}, {L"Second Terrace", 4, 50}, {L"A Field of Your Own", 5, 37}, {L"Ferro", 4, 2}, {L"Lanterns, Downhill", 3, 41}, {L"Harvest Clock", 7, 18}};
const std::vector<line> others{{L"Deep End", 4, 20}, {L"Lane Six", 3, 33}, {L"Underwater Radio", 5, 2}, {L"Chlorine", 2, 48}, {L"Moon on Tiles", 6, 10},
    {L"Towel Dry", 3, 19}, {L"Last Length", 4, 44}, {L"Lights Off", 5, 51}};

const std::vector<line>& lines_of(const std::string& cover) { return cover == "red" ? red : cover == "light" ? light : cover == "green" ? green : others; }

} // namespace

const std::vector<album>& invented_albums() {
    static const std::vector<album> all = [] {
        std::vector<album> made;
        for (const sketch& s : sketches) {
            album a;
            a.id = std::string("a-") + s.cover;
            a.name = s.name;
            a.artist_name = s.artist;
            std::string artist_id = "r-";
            for (const wchar_t* c = s.artist; *c; ++c) artist_id += static_cast<char>(*c == L' ' ? '-' : *c);
            a.by = {{s.artist, artist_id}};
            a.year = a.original_year = s.year;
            a.cover = {s.cover};
            a.accent = accents[s.accent];
            a.rating = s.rating;
            a.media = L"CD";
            for (const line& l : lines_of(s.cover)) a.duration += (l.minutes * 60 + l.seconds) * 1000, ++a.song_count;
            if (s.heard) {
                a.progress = progress::unfinished;
                a.heard = static_cast<float>(s.heard) / 100;
                a.resume = album::resume_at{a.song_count * s.heard / 100, 40000, L"Work laptop"};
            }
            made.push_back(std::move(a));
        }
        return made;
    }();
    return all;
}

std::vector<song> invented_songs(const album& a) {
    std::vector<song> all;
    for (const line& l : lines_of(a.cover.id.substr(0, a.cover.id.find('.')))) {
        song s;
        s.track = static_cast<int>(all.size()) + 1;
        s.id = a.id + "-" + std::to_string(s.track);
        s.album_id = a.id;
        s.title = l.title;
        s.album_name = a.name;
        s.artist_name = s.album_artist = a.artist_name;
        s.by = a.by;
        s.year = a.year;
        s.duration = (l.minutes * 60 + l.seconds) * 1000;
        s.cover = a.cover;
        all.push_back(std::move(s));
    }
    return all;
}

std::vector<song> playlist_songs() {
    std::vector<song> all;
    for (const auto& a : invented_albums())
        for (auto& s : invented_songs(a))
            if (s.track == 2 && all.size() < 8) all.push_back(std::move(s));
    all.push_back(all.front()); // a playlist can have a song twice
    return all;
}
