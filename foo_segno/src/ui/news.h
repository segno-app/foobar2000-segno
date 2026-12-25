#pragma once

#include "ui/buttons.h"
#include "ui/page.h"

namespace segno {

// One line over the page's foot: Segno does not answer, with Try Again (REQ-SES-07, REQ-SES-08), or for some seconds what did not work,
// or what was done, with Undo.
class news : public buttons {
public:
    explicit news(const page_tools& t);
    void changed(change c);
    bool seen() const { return !m_words.empty(); }
    void lay(float left, float right, float foot); // in the middle of this room, and never wider

    int stops() const override { return m_button ? 1 : 0; }
    float step(passed t) override;
    void draw(painter& p, const paints& c) override;
    void said(std::vector<said_words>& all) const override { all.push_back({m_state}), all.push_back({m_notice, m_notices}); } // the state also under a notice
    spoken told(int stop, int row = -1) const override;

private:
    void pressed(int) override;
    std::wstring name_of(int) const override { return m_button; } // it is a stop only while there is one
    void show();
    const page_tools& m_tools;
    const wchar_t* m_button = nullptr; // its word
    float m_button_width = 0;
    std::optional<service::dislike> m_undo;
    std::wstring m_words;
    std::wstring m_state, m_notice; // one of them is shown: of the connection, or a notice
    int m_notices = 0;              // how many there were
    float m_leaves = never; // seconds until the notice goes
    float m_left = 0, m_right = 0, m_foot = 0; // its room
};

} // namespace segno
