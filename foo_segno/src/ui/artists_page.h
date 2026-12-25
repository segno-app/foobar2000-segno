#pragma once

#include "ui/shelf.h"
#include "ui/trouble.h"

namespace segno {

// The artists played last, and all of them by name under their letters. Round.
class artists_page : public page {
public:
    explicit artists_page(const page_tools& t);

    std::wstring name() const override { return L"Artists"; }
    void shown() override { load(); }
    void changed(change c) override;
    void place(const rect& area) override;

private:
    tiles::actions actions_of(const std::vector<artist>& these);
    void load();
    void show();
    void lay();
    const page_tools& m_tools;
    struct answered {
        std::vector<artist> artists;
        bool here = false, failed = false;
    } m_played, m_named;
    shelf m_recent;
    tiles m_covers;
    trouble m_trouble;
};

} // namespace segno
