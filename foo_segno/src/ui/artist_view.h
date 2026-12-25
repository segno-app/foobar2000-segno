#pragma once

#include "ui/music_handle.h"
#include "ui/start_buttons.h"
#include "ui/cover_picture.h"
#include "ui/tiles.h"
#include "ui/trouble.h"

namespace segno {

// An artist's page: the picture, the name, the buttons, and the albums, the oldest first (REQ-BRW-05).
class artist_view : public page {
public:
    artist_view(const page_tools& t, std::string id, std::wstring name);

    std::wstring name() const override { return m_artist.name; }
    cover_id coloured_by() const override;
    void shown() override { load(); }
    void changed(change c) override;
    void place(const rect& area) override;
    void draw_words(painter& p, const paints& c) override;
    menu menu_at(std::optional<point> at) override; // the artist's, on the picture and the name

private:
    void load();
    void follow(); // what plays, for the word on Play
    void lay();
    const page_tools& m_tools;
    artist m_artist;
    std::vector<album> m_albums;
    bool m_loaded = false, m_failed = false;
    music_handle m_picture;
    start_buttons m_starts;
    tiles m_covers;
    trouble m_trouble;
};

} // namespace segno
