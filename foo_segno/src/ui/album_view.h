#pragma once

#include "ui/buttons.h"
#include "ui/links.h"
#include "ui/music_handle.h"
#include "ui/song_list.h"
#include "ui/stars.h"
#include "ui/start_buttons.h"
#include "ui/cover_picture.h"
#include "ui/trouble.h"

namespace segno {

// The facts of an album, folded or not (REQ-BRW-04).
class details : public buttons {
public:
    explicit details(const page_tools& t) : buttons(1), m_tools(t) {}
    void show(const album& a);
    float lay(float left, float top, float width); // gives its height
    int stops() const override { return m_facts.empty() ? 0 : 1; }
    spoken told(int stop, int row = -1) const override;
    void draw(painter& p, const paints& c) override;
    std::function<void()> folded; // its height is another now

private:
    void pressed(int) override;
    std::wstring name_of(int) const override { return L"Details"; }
    const page_tools& m_tools;
    std::vector<std::pair<const wchar_t*, std::wstring>> m_facts;
    std::wstring m_genres;
};

// An album's page: cover and facts at the left, title, buttons and songs at the right (REQ-BRW-04). What the maker knows of the album
// stands there at once.
class album_view : public page {
public:
    album_view(const page_tools& t, album known);

    std::wstring name() const override { return m_album.name; }
    cover_id coloured_by() const override;
    void shown() override { load(); }
    void changed(change c) override;
    void place(const rect& area) override;
    void draw_words(painter& p, const paints& c) override;
    menu menu_at(std::optional<point> at) override; // the album's, beside its songs
    int first_stop() const override { return std::min(m_artists.stops(), stops() - 1); } // Play, or Try Again

private:
    void load();
    void show_album();
    void show_songs();
    void follow(); // the live queue
    menu menu_of(size_t line) const;
    void lay();

    const page_tools& m_tools;
    album m_album;
    std::vector<song> m_songs;
    bool m_loaded = false, m_failed = false;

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
