#pragma once

#include "ui/shelf.h"
#include "ui/trouble.h"

namespace segno {

// The artists played last, as circles, and below them all by name, in rows under their letters.
class artists_page : public page {
public:
    explicit artists_page(const page_tools& t);

    std::wstring name() const override { return L"Artists"; }
    void shown() override { load(); }
    void changed(change c) override;
    void place(const rect& area) override;
    void draw_words(painter& p, const paints& c) override;

private:
    tiles::actions actions_of(const std::vector<artist>& these);
    void load();
    void show();
    void lay();
    const page_tools& m_tools;
    struct answered {
        std::vector<artist> artists;
        bool here = false, whole = false, failed = false; // here and not whole: only the beginning
    } m_played, m_named;
    shelf m_recent;
    tiles m_covers;
    trouble m_trouble;
    rect m_head{}; // of all of them
};

} // namespace segno
