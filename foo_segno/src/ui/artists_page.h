#pragma once

#include "ui/tiles.h"
#include "ui/trouble.h"

namespace segno {

// All artists by name, round, under their letters.
class artists_page : public page {
public:
    explicit artists_page(const page_tools& t);

    std::wstring name() const override { return L"Artists"; }
    void shown() override { load(); }
    void changed(change c) override;
    void place(const rect& area) override;

private:
    void load();
    void lay();
    const page_tools& m_tools;
    std::vector<artist> m_artists;
    bool m_loaded = false, m_failed = false;
    tiles m_covers;
    trouble m_trouble;
};

} // namespace segno
