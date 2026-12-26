#pragma once

#include "ui/shelf.h"
#include "ui/text_field.h"
#include "ui/trouble.h"

namespace segno {

// The artists played last, as circles, and below them all by name, in rows under their letters, with a filter field.
class artists_page : public page {
public:
    explicit artists_page(const page_tools& t);

    std::wstring name() const override { return L"Artists"; }
    void shown() override { load(); }
    void active(bool on) override;
    void changed(change c) override;
    void place(const rect& area) override;
    float step(passed t) override;
    void draw_words(painter& p, const paints& c) override;

    // For tests without a window: sets the filter text and applies it.
    void filter(const std::wstring& words);

private:
    struct filter_box : text_field {
        filter_box(const page_tools& t, actions a) : text_field(t, L"Filter artists", L"Filter artists", false, std::move(a)) {}
        int stops() const override { return width(area()) > 0 ? 1 : 0; }
        void draw(painter& p, const paints& c) override;
    };
    tiles::actions actions_of(const std::vector<artist>& these);
    void load();
    void show();
    void lay();
    void focus_filter();
    void focus_list();
    const page_tools& m_tools;
    struct answered {
        std::vector<artist> artists;
        bool here = false, whole = false, failed = false; // here and not whole: only the beginning
    } m_played, m_named;
    std::vector<artist> m_shown; // matching the filter
    std::wstring m_needle;
    bool m_active = false;
    shelf m_recent;
    filter_box m_filter;
    tiles m_covers;
    trouble m_trouble;
    rect m_head{}, m_filter_at{}; // of all of them, and the filter field
};

} // namespace segno
