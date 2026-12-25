#pragma once

#include "ui/music_handle.h"
#include "ui/song_list.h"
#include "ui/start_buttons.h"
#include "ui/cover_picture.h"
#include "ui/trouble.h"

namespace segno {

// A playlist's page, laid out like an album's: the picture and what its owner wrote at the left, the name, buttons and songs at the right.
// What the maker knows of it stands there at once.
class playlist_view : public page {
public:
    playlist_view(const page_tools& t, playlist known);
    const std::string& id() const { return m_playlist.id; }

    std::wstring name() const override { return m_playlist.name; }
    std::optional<shown_cover> large() const override { return large_at(m_cover_place.area(), face_of(m_playlist), m_cover_place.leans(), {}); }
    void shown() override { load(); }
    void changed(change c) override;
    void place(const rect& area) override;
    void draw_words(painter& p, const paints& c) override;
    menu menu_at(std::optional<point> at) override; // the playlist's, beside its songs

private:
    void load();
    void show();
    void follow(); // the live queue
    menu menu_of(size_t line) const;
    void lay();

    const page_tools& m_tools;
    playlist m_playlist;
    std::vector<song> m_songs;
    bool m_loaded = false, m_failed = false;

    rect m_title{};
    std::wstring m_facts;
    std::vector<std::wstring> m_comment; // its lines
    music_handle m_cover_place;
    steady_cover m_cover;
    start_buttons m_starts;
    song_list m_list;
    trouble m_trouble;
};

} // namespace segno
