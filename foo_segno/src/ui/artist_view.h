#pragma once

#include "draw/headline.h"
#include "ui/cover_picture.h"
#include "ui/details.h"
#include "ui/discography.h"
#include "ui/music_handle.h"
#include "ui/start_buttons.h"
#include "ui/trouble.h"

namespace segno {

// An artist's page: the picture with the facts under it, the name and the buttons, and beside the picture the albums, which scroll alone
// (REQ-BRW-05). The wheel and the keys that scroll reach them from everywhere on the page.
class artist_view : public page {
public:
    // cover: where it is known already, so that the picture is there at once.
    artist_view(const page_tools& t, std::string id, std::wstring name, cover_id cover = {});

    std::wstring name() const override { return m_artist.name; }
    std::optional<shown_cover> large() const override { return large_at(m_picture.area(), own_face_of(m_artist, m_loaded), m_picture.leans()); }
    void shown() override { load(); }
    void changed(change c) override;
    void place(const rect& area) override;
    void draw_words(painter& p, const paints& c) override;
    void wheel(float notches) override;
    bool key(const key_press& k) override;
    menu menu_at(std::optional<point> at) override; // the artist's, beside the albums

private:
    void load();
    void follow(); // what plays, for the word on Play
    void lay();
    const page_tools& m_tools;
    artist m_artist;
    bool m_loaded = false, m_failed = false, m_any = false; // m_any: there are albums
    rect m_name{};
    headline m_title;
    music_handle m_picture;
    start_buttons m_starts;
    discography m_releases;
    details m_details;
    trouble m_trouble;
};

} // namespace segno
