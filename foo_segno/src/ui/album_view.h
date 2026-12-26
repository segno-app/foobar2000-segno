#pragma once

#include "ui/details.h"
#include "ui/links.h"
#include "ui/music_handle.h"
#include "ui/song_list.h"
#include "ui/stars.h"
#include "ui/start_buttons.h"
#include "ui/cover_picture.h"
#include "ui/trouble.h"

namespace segno {

// An album's page: cover and facts at the left, title, buttons and songs at the right (REQ-BRW-04). What the maker knows of the album
// stands there at once.
class album_view : public page {
public:
    album_view(const page_tools& t, album known);

    std::wstring name() const override { return m_album.name; }
    cover_id coloured_by() const override;
    std::optional<window_colors> coloured_with() const override { return m_album.colors; }
    std::optional<shown_cover> large() const override { return large_at(m_cover_place.area(), {m_album.cover}, m_cover_place.leans()); }
    void shown() override { load(); }
    void changed(change c) override;
    void place(const rect& area) override;
    float step(passed t) override;
    void draw_words(painter& p, const paints& c) override;
    menu menu_at(std::optional<point> at) override; // the album's, beside its songs
    int first_stop() const override { return std::min(m_artists.stops(), stops() - 1); } // Play, or Try Again

private:
    void load();
    void show_album();
    void show_songs();
    void follow(); // the live queue, and the time
    menu menu_of(size_t line) const;
    void lay();

    const page_tools& m_tools;
    album m_album;
    std::vector<song> m_songs;
    bool m_loaded = false, m_failed = false;
    float m_minute = 60; // what is left of it
    std::time_t m_facts_at = 0; // clock time when Stopped was last built

    rect m_title{}, m_line{};
    music_handle m_cover_place;
    steady_cover m_cover;
    links m_artists;
    start_buttons m_starts;
    stars m_stars;
    song_list m_list;
    details m_details;
    trouble m_trouble;
};

} // namespace segno
