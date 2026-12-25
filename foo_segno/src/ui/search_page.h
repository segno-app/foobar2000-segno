#pragma once

#include "ui/result_tiles.h"
#include "ui/song_list.h"
#include "ui/tab_line.h"
#include "ui/trouble.h"

#include <array>

namespace segno {

// What Segno finds for the words in the search box: artists, albums and songs below each other, or all of one kind (design guide §6).
class search_page : public page {
public:
    search_page(const page_tools& t, std::wstring words);

    const std::wstring& words() const { return m_words; }
    void ask(std::wstring words); // the results before stay until there is an answer
    void open_best();             // Enter in the search box. Before the answer is there it waits for it

    std::wstring name() const override { return L"Search results"; }
    void shown() override;
    void changed(change c) override;
    void place(const rect& area) override;
    void wheel(float notches) override { m_waits = false, page::wheel(notches); }
    void drag(point at) override { m_waits = false, page::drag(at); }
    bool key(const key_press& k) override { return m_waits = false, page::key(k); }
    float step(passed t) override;
    int first_stop() const override;

private:
    struct kind_heading : buttons { // the kind, how many there are, and the way to all of them
        kind_heading(search_page& s, int tab) : buttons(1), of(s), tab(tab) {}
        void lay(float left, float top, float width);
        int stops() const override { return m_buttons[0].on ? 1 : 0; }
        void draw(painter& p, const paints& c) override;
        void pressed(int) override { of.choose(tab); }
        std::wstring name_of(int) const override;
        search_page& of;
        const int tab;
        int total = 0;
        bool all_link = false;
    };
    static int count(const search_results& r, int tab);
    static int total(const search_results& r, int tab);
    void load();
    void take(search_results r, std::wstring words);
    void lengthen(search_results r, int least); // asks for more of the tab's kind until there are so many
    void choose(int tab);                       // 0: all kinds
    std::optional<result_kind> best() const;
    void show();
    void lay();

    const page_tools& m_tools;
    std::wstring m_words;
    search_results m_found;
    std::wstring m_answered; // the words that m_found belongs to
    bool m_have = false, m_failed = false;
    bool m_opens = false;     // Enter was pressed before the answer came
    bool m_reading = false;   // more of one kind
    bool m_waits = false;     // it did not come: asked again when the user scrolls, not by itself
    int m_turn = 0;           // what was asked before another question is of no use any more
    size_t m_columns = 0;
    tab_line m_tabs;
    std::array<kind_heading, 3> m_headings;
    result_tiles m_artists, m_albums;
    song_list m_songs;
    trouble m_trouble;
};

} // namespace segno
