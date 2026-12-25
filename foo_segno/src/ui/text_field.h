#pragma once

#include "ui/page.h"

#include <string>

namespace segno {

// A text field of Windows' own (FB-SES-03) with a frame of ours: a child window of the panel, which lies over what is drawn. Tab, Enter
// and Esc leave it for the page.
//
// UI thread only; belongs to its page. The child window lives from open() to close(), and never longer than the field.
class text_field : public part {
public:
    struct actions {
        std::function<void()> entered, escaped;
        std::function<void()> clicked; // it got the keyboard by itself: the page has to know
        std::function<void()> changed; // also by text()
        std::function<bool(const key_press&)> key; // for keys that are no letters; true: used
    };
    text_field(const page_tools& t, std::wstring name, std::wstring hint, bool secret, actions a)
        : m_tools(t), m_name(std::move(name)), m_hint(std::move(hint)), m_secret(secret), m_do(std::move(a)) {}
    ~text_field() { close(); }

    // what: said before its name by a screen reader, because Windows knows nothing of what is drawn around it (FB-UI-06).
    void open(const std::wstring& what = {});
    void close();
    bool is_open() const { return m_edit != nullptr; }
    std::wstring text() const;
    void text(const std::wstring& t);
    void select_all();
    void lock(bool on); // while the sign-in runs
    void show(const rect& area, float scrolled, std::optional<rect> clip = {}); // the frame's place, how far the page has scrolled, and where it may show

    void draw(painter& p, const paints& c) override;
    bool press(point at, mouse_press c) override; // beside the letters, on the frame
    int stops() const override { return 1; }
    spoken told(int, int = -1) const override { return {.is = spoken::role::field, .name = m_name, .at = area()}; }
    // The letters go in here only while the panel has the keyboard: a page that wants them must not take them from elsewhere.
    void focus(int stop) override;
    void show_ring(bool on) override;

protected:
    bool here() const { return m_edit && GetFocus() == m_edit; } // the letters come in here
    void take_colours(const paints& c);
    float m_letters_from = 0; // from the left edge; 0: as in a form

private:
    static LRESULT CALLBACK procedure(HWND w, UINT m, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR self);
    LRESULT message(UINT m, WPARAM wp, LPARAM lp);
    LRESULT coloured(HDC dc);
    void draw_hint();
    void name_window(const std::wstring* name) const; // nothing: it is about to go
    void take();                                           // the letters, when it is its turn
    void later(const std::function<void()>& f) const { m_tools.box->post(alive(), f); } // in a message of the panel, not of this window

    const page_tools& m_tools;
    const std::wstring m_name, m_hint;
    const bool m_secret;
    const actions m_do;
    std::wstring m_text; // while there is no window
    HWND m_edit = nullptr;
    RECT m_place{};
    int m_height = 0; // of the letters
    HFONT m_font = nullptr;
    HBRUSH m_brush = nullptr;
    field_colours m_colours{};
    COLORREF m_brush_colour = 0;
};

} // namespace segno
