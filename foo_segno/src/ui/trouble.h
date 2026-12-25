#pragma once

#include "ui/buttons.h"
#include "ui/page.h"

namespace segno {

// What a page says in the place of what it cannot show, with Try Again where that can help.
class trouble : public buttons {
public:
    trouble(const page_tools& t, std::function<void()> again);

    // From an answer without a value. what: "these albums".
    void failed(bool gone, std::wstring_view what);
    void say(std::wstring words); // nothing went wrong, but there is nothing to show either
    void lay(float left, float top, float width);

    int stops() const override { return m_can_try ? 1 : 0; }
    void draw(painter& p, const paints& c) override;
    void said(std::vector<said_words>& all) const override { all.push_back({m_words}); }

private:
    void pressed(int) override { m_again(); }
    std::wstring name_of(int) const override;
    const std::function<void()> m_again;
    const float m_button_width;
    std::wstring m_words;
    bool m_can_try = false;
};

} // namespace segno
