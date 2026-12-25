#pragma once

#include "ui/shelf.h"
#include "ui/trouble.h"

#include <array>

namespace segno {

// Recently played with its last album large, New in library, Best new, and the playlists (REQ-BRW-02).
class home_page : public page {
public:
    explicit home_page(const page_tools& t);

    std::wstring name() const override { return L"Home"; }
    void shown() override { load(); }
    void changed(change c) override;
    void place(const rect& area) override;

private:
    enum { recent, added, best, playlist_shelf, count };
    struct answered { // each shelf comes on its own; what one of them cannot get does not empty the others
        std::vector<album> albums;
        bool here = false, failed = false;
    };
    tiles::actions albums_of(int which, size_t skip = 0);
    void load();
    void show();
    void lay();

    const page_tools& m_tools;
    std::array<answered, count> m_got;
    std::vector<album> m_recent; // without the one that plays
    std::vector<playlist> m_playlists;
    std::string m_playing; // the album that is left out
    tiles m_large;
    shelf m_beside, m_added, m_best, m_lists;
    trouble m_trouble;
};

} // namespace segno
