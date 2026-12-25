#pragma once

#include "ui/part.h"

#include <vector>

namespace segno {

// A part made of buttons: what mouse and keyboard do to them is the same everywhere. The heirs say where they are, how they look
// and what they do.
class buttons : public part {
public:
    float step(passed t) override;
    void hover(std::optional<point> at) override;
    hint tip() const override;
    bool press(point at, mouse_press c) override;
    void drag(point at) override { hover(at); }
    void release(point at) override;
    void cancel() override { m_down = -1; }
    int stops() const override { return static_cast<int>(m_buttons.size()); }
    bool key(const key_press& k) override; // Space and Enter
    spoken told(int stop, int row = -1) const override;
    void use(int stop, int row = -1) override;

protected:
    explicit buttons(size_t count) : m_buttons(count) {}

    struct entry {
        rect at{};
        bool on = true; // off: it is there, but cannot be used now
        spring hover{0, 30};
    };
    std::vector<entry> m_buttons; // in reading order, never more or fewer

    // What is under the button's sign: pointed at, chosen, and the frame while the keyboard is on it.
    void draw_plate(painter& p, const paints& c, int index, bool chosen) const;
    // Over a button with a look of its own, while it is pointed at.
    void draw_pointed(painter& p, int index, const rect& r, float corner, const colour& c) const;
    // A word in a row of them, one of which is chosen and has the short bar under it.
    void draw_tab(painter& p, const paints& c, int index, const wchar_t* word, bool marked) const;
    virtual void pressed(int index) = 0;
    virtual std::wstring words_of(int /*index*/) const { return {}; } // for the tooltip, of a button with only a sign
    virtual std::wstring keys_of(int /*index*/) const { return {}; }  // that do the same
    virtual std::wstring name_of(int index) const { return words_of(index); } // for a screen reader: every button has one
    spoken told_tab(int index, bool marked, int place, int of) const;

private:
    int find(point at) const;
    int m_down = -1;
};

} // namespace segno
