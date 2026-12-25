#pragma once

#include "ui/buttons.h"
#include "ui/page.h"

namespace segno {

// Play with the other ways to play beside it, Shuffle, and on some pages "…": the same on the pages of albums, artists and playlists (design
// guide §8). UI thread only; a member of its page.
class start_buttons : public buttons {
public:
    struct actions {
        std::function<void()> play, shuffle;
        std::function<void(const rect& button)> ways, more; // open a menu below the button
    };
    start_buttons(const page_tools& t, actions a) : buttons(count), m_tools(t), m_do(std::move(a)) {}

    // word: Play, Pause, Resume. on: there is something to play.
    void show(std::wstring word, bool on, bool with_more);
    void lay(float left, float top, float most); // without room the words but the first one go

    int stops() const override { return m_with_more ? count : count - 1; }
    void draw(painter& p, const paints& c) override;

private:
    enum { play, ways, shuffle, more, count };
    void pressed(int index) override;
    std::wstring name_of(int index) const override; // in full, also when there is no room for it (design guide §8)
    std::wstring words_of(int index) const override { return index == more ? L"More options" : index == shuffle && !m_shuffle_word ? L"Shuffle" : L""; }

    const page_tools& m_tools;
    const actions m_do;
    std::wstring m_word, m_shown;
    bool m_with_more = false, m_shuffle_word = true;
};

} // namespace segno
