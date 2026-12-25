#pragma once

#include "ui/buttons.h"
#include "ui/page.h"

namespace segno {

// One line over the page's foot: Segno does not answer, with Try Again (REQ-SES-07, REQ-SES-08), or for some seconds what did not work.
class news : public buttons {
public:
    explicit news(const page_tools& t);
    void changed(change c);
    bool seen() const { return !m_words.empty(); }
    void lay(float middle, float foot);

    int stops() const override { return m_can_try ? 1 : 0; }
    float step(passed t) override;
    void draw(painter& p, const paints& c) override;

private:
    void pressed(int) override { m_tools.segno.try_again(); }
    void show();
    const page_tools& m_tools;
    const float m_button_width;
    std::wstring m_words;
    std::wstring m_notice;
    float m_leaves = never; // seconds until the notice goes
    bool m_can_try = false;
    point m_at{};
};

} // namespace segno
