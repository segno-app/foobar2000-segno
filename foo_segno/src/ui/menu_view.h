#pragma once

#include "draw/highlight.h"
#include "draw/scroller.h"
#include "ui/part.h"

namespace segno {

// One menu, or the one at an entry's side, as it is drawn (FB-UI-05). As in Windows' own menus there is one entry that mouse and keyboard
// share: the one that has the keyboard, and the highlight glides to it. What an entry does is up to its owner, window/popup_menu.h. Lines between groups are no stops.
//
// UI thread only. The menu must live longer.
class menu_view : public part {
public:
    menu_view(const painter& p, const menu& m, bool at_side, std::wstring name, std::function<void(int)> used);

    D2D1_SIZE_F size() const { return m_size; } // with nothing cut off
    const menu_item& entry(int stop) const { return *m_rows[static_cast<size_t>(stop)].of; }
    rect place_of(int stop) const; // on the window
    int stop_at(point at) const;   // that can be used, or -1
    int first() const { return next(-1, 1); }
    int next(int from, int by) const; // round the end; also what is off, so that a screen reader finds it
    // Of those that begin with this letter the next one. only: there is no other.
    struct match { int stop = -1; bool only = false; };
    match with_letter(wchar_t c) const;
    void open(int stop) { m_open = stop; } // the one whose menu is open, or -1
    void turn(float notches);
    scroller& scroll() { return m_scroll; }

    void place(const rect& area) override;
    float step(passed t) override;
    void draw(painter& p, const paints& c) override;
    int stops() const override { return static_cast<int>(m_rows.size()); }
    void focus(int stop) override; // brings it into sight
    rect focus_place() const override { return focused() < 0 ? area() : place_of(focused()); }
    std::wstring name() const override { return m_name; }
    spoken told(int stop, int row = -1) const override;
    void use(int stop, int row = -1) override;

private:
    struct row {
        const menu_item* of;
        float top; // while nothing is scrolled
    };
    void draw_row(painter& p, const paints& c, int stop) const;
    int lit() const { return focused() < 0 ? m_open : focused(); }
    rect all() const; // the entries, where they are now that they are scrolled

    const std::wstring m_name;
    const std::function<void(int)> m_used;
    std::vector<row> m_rows;
    std::vector<float> m_lines;
    bool m_signs = false; // any entry has a sign or a check, so that all keep a place for one
    int m_open = -1;
    D2D1_SIZE_F m_size{};
    scroller m_scroll;
    highlight m_light;
};

} // namespace segno
