#pragma once

#include "draw/highlight.h"
#include "ui/buttons.h"
#include "ui/composite.h"

#include <functional>
#include <string>
#include <vector>

namespace segno {

// One line of a flyout. `run` holds what was shown, as in menu.h.
struct flyout_row {
    std::string id;                    // tells it from the others when they change
    std::wstring words, below, aside;  // a second line; in secondary ink behind the words, for a command at its end
    std::function<void()> run;         // empty: it cannot be chosen now
    std::function<void(painter&, const paints&, const rect&)> picture; // its place is as wide as in flyout_look
    bool lit = false;                  // it plays: the words are stronger
    bool checked = false, waits = false;
    wchar_t sign = 0, below_sign = 0;  // before the words, in the accent; before the second line
    std::function<void(painter&, const paints&, const rect&)> end; // a second picture, as wide as in flyout_look
    std::wstring tip;
    bool sign_away = false;            // it is another device's, so it is quieter (design guide §5)
    std::wstring sign_words;           // what the sign says, for a screen reader
};
struct flyout_look {
    std::wstring head, below;
    float wide, row, picture = 0, end = 0; // the width of all, the height of a row, the widths of its pictures
};
struct flyout_content {
    std::wstring note; // under the head, also why there are no rows
    std::vector<flyout_row> rows, commands; // the commands stand below a line, while the rows scroll
};

// The rows, or the commands.
class flyout_rows : public buttons {
public:
    explicit flyout_rows(std::function<void(std::function<void()>)> chosen) : buttons(0), m_chosen(std::move(chosen)) {}
    void show(std::vector<flyout_row> rows); // the row that has the keyboard keeps it
    const std::vector<flyout_row>& rows() const { return m_rows; }
    void lay(float left, float top, float wide, float row, float picture, float end);
    void asides_at_end() { m_aside_at_end = true; }

    float step(passed t) override;
    void hover(std::optional<point> at) override;
    void draw(painter& p, const paints& c) override;
    int first_stop() const override; // the one with the check
    spoken told(int stop, int row = -1) const override;
    rect focus_place() const override;

private:
    std::wstring words_of(int index) const override { return m_rows[static_cast<size_t>(index)].tip; }
    std::wstring name_of(int index) const override;
    void pressed(int index) override { m_chosen(m_rows[static_cast<size_t>(index)].run); }

    const std::function<void(std::function<void()>)> m_chosen;
    std::vector<flyout_row> m_rows;
    highlight m_light;
    bool m_aside_at_end = false;
    float m_picture = 0, m_end = 0, m_turn = 0; // of the ring of a row that waits
};

// What opens at a button and lies over everything until something is chosen or the mouse is pressed elsewhere: Play On, the DJs, the
// earlier queues. Drawn, because Windows' menus have neither covers nor second lines (design guide §6).
//
// UI thread only. The frame owns the one there is; its place is the whole panel, so that every press comes to it.
class flyout : public composite {
public:
    using maker = std::function<flyout_content()>;
    explicit flyout(std::function<void()> close);

    void open(const rect& from, bool above, flyout_look look, maker make);
    void close() { m_make = {}; }
    bool seen() const { return static_cast<bool>(m_make); }
    void changed(); // what it shows may be different

    std::wstring name() const override; // with what it says
    spoken told(int stop, int row = -1) const override;
    void place(const rect& area) override;
    void draw_words(painter& p, const paints& c) override;
    void hover(std::optional<point> at) override;
    bool press(point at, mouse_press c) override;
    void release(point at) override;
    void cancel() override;
    menu menu_at(std::optional<point>) override { return {}; }
    bool key(const key_press& k) override; // Up and Down go through all of it
    int first_stop() const override { return m_list.rows.first_stop(); }

private:
    struct list : composite {
        explicit list(std::function<void(std::function<void()>)> chosen) : rows(std::move(chosen)) { consist_of({&rows}), m_scroll.fades = false; }
        void lay(const rect& area, const flyout_look& l);
        flyout_rows rows;
    };
    void choose(std::function<void()> run);
    void fill();
    void lay();

    const std::function<void()> m_close;
    maker m_make;
    int m_turn = 0; // which one it is, of all that were opened
    flyout_look m_look{};
    std::wstring m_note;
    rect m_button{}, m_box{};
    float m_line = 0; // where the line stands, or 0
    bool m_above = false;
    bool m_down = false, m_late = false; // nothing changes under a press
    list m_list;
    flyout_rows m_commands;
};

} // namespace segno
