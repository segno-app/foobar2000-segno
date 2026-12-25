#pragma once

#include "ui/buttons.h"
#include "ui/question.h"
#include "ui/text_field.h"

namespace segno {

// A question over everything, which has mouse and keyboard until it is answered. Drawn like the flyouts, so that it has their look; its
// text field is Windows' own.
//
// UI thread only. The frame owns the one there is; its place is the whole panel. What comes after it was closed is dropped.
class dialog : public composite {
public:
    // take: gives one of its stops the keyboard, as root::set_focus does.
    dialog(const page_tools& t, std::function<void()> close, std::function<void(int stop)> take);

    void open(question q);
    void close();
    bool seen() const { return m_open; }

    std::wstring name() const override; // with what it says
    spoken told(int stop, int row = -1) const override;
    void said(std::vector<said_words>& all) const override { all.push_back({m_fault}); }
    void place(const rect& area) override;
    float step(passed t) override;
    void draw_words(painter& p, const paints& c) override;
    bool press(point at, mouse_press c) override;
    int first_stop() const override { return m_asked.field.empty() ? 1 : 0; } // the field, or Cancel
    bool key(const key_press& k) override; // Esc

private:
    struct answers : buttons {
        explicit answers(dialog& d) : buttons(2), of(d) {}
        void lay(const rect& foot);
        void draw(painter& p, const paints& c) override;
        void pressed(int index) override { index ? of.m_close() : of.run(); }
        std::wstring name_of(int index) const override { return index ? L"Cancel" : of.m_asked.button; }
        dialog& of;
    };
    std::wstring words() const; // of the field
    bool can() const { return !m_waits && (m_asked.field.empty() || !words().empty()); }
    void run();

    const page_tools& m_tools;
    const std::function<void()> m_close;
    question m_asked;
    std::wstring m_fault;
    bool m_open = false, m_waits = false;
    int m_turn = 0; // which question an answer is for
    rect m_box{};
    text_field m_field;
    answers m_answers;
};

} // namespace segno
