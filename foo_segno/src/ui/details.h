#pragma once

#include "ui/buttons.h"
#include "ui/page.h"

namespace segno {

// The facts under the large cover of an album or an artist, folded or not (REQ-BRW-04, REQ-BRW-05). Folded it is on all of these pages.
//
// UI thread only; a member of its page.
class details : public buttons {
public:
    struct fact {
        const wchar_t* label;
        std::wstring value; // empty: it is not shown
        wchar_t sign = 0;   // before the value
    };
    explicit details(const page_tools& t) : buttons(1), m_tools(t) {}
    void show(std::vector<fact> facts, const std::vector<std::wstring>& genres); // of the genres the first ones are seen also when it is folded
    float lay(float left, float top, float width); // gives its height
    int stops() const override { return m_facts.empty() ? 0 : 1; }
    spoken told(int stop, int row = -1) const override;
    void draw(painter& p, const paints& c) override;
    std::function<void()> folded; // its height is another now

private:
    void pressed(int) override;
    std::wstring name_of(int) const override { return L"Details"; }
    const page_tools& m_tools;
    std::vector<fact> m_facts;
    std::wstring m_genres;
};

std::wstring genres_in_line(const std::vector<std::wstring>& genres);
std::wstring plays_line(int count, int64_t last); // 212 · last today

} // namespace segno
