#pragma once

#include "draw/scroller.h"
#include "ui/page.h"

#include <string>

namespace segno {

// A page that has only its title yet. In a panel too low for it, it scrolls.
class title_page : public page {
public:
    explicit title_page(std::wstring title) : m_title(std::move(title)) {}
    float scrolled() const { return m_scroller.y(); }

    void place(const rect& area) override;
    float step(passed t) override { return m_scroller.step(t); }
    void draw(painter& p, const paints& c) override;
    bool press(point at, bool twice) override;
    void drag(point at) override { m_scroller.drag(at); }
    void wheel(float notches) override;
    bool key(const key_press& k) override;

private:
    std::wstring m_title;
    scroller m_scroller;
};

} // namespace segno
