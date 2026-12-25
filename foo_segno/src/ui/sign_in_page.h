#pragma once

#include "draw/ground.h"
#include "ui/buttons.h"
#include "ui/text_field.h"

#include <array>

namespace segno {

// What the panel shows without a sign-in (FB-SES-01): address, name and password, and what went wrong at the field it belongs to
// (FB-SES-02). It covers the whole panel.
class sign_in_page : public page {
public:
    // take: gives one of this page's stops the keyboard, as root::set_focus does.
    sign_in_page(const page_tools& t, std::function<void()> menu, std::function<void(int stop)> take);

    void open(bool on); // the text fields exist only while it is shown
    void begin();       // the first empty field gets the keyboard, when the panel has it
    light_place light() const;

    std::wstring name() const override { return L"Sign in to Segno"; }
    void said(std::vector<std::wstring>& all) const override { if (m_wrong >= 0) all.push_back(m_fault); }
    void place(const rect& area) override;
    float step(passed t) override;
    void draw(painter& p, const paints& c) override;
    void draw_words(painter& p, const paints& c) override;
    bool key(const key_press& k) override; // Esc

private:
    enum { address, user, password, field_count };
    struct doing : buttons { // Sign in; Cancel while it runs
        explicit doing(sign_in_page& s) : buttons(2), of(s) {}
        int stops() const override { return of.m_running ? 2 : 1; }
        void draw(painter& p, const paints& c) override;
        void pressed(int index) override { index ? of.cancel() : of.sign_in(); }
        void lay(const rect& r);
        std::wstring name_of(int index) const override { return index ? L"Cancel" : L"Sign in"; }
        sign_in_page& of;
    };
    struct menu_button : buttons {
        explicit menu_button(std::function<void()> f) : buttons(1), open(std::move(f)) {}
        void lay(const rect& r) { place(r), m_buttons[0].at = r; }
        void draw(painter& p, const paints& c) override;
        void pressed(int) override { open(); }
        std::wstring words_of(int) const override { return L"Menu"; }
        const std::function<void()> open;
    };
    int first_empty() const; // field_count: none
    void enter();            // Enter goes on to what is empty, or signs in
    void sign_in();
    void cancel();
    void run(bool on);
    void failed(sign_in_fault f);
    void draw_logo(painter& p, const paints& c, const rect& r) const;
    void draw_waveform(painter& p, const paints& c) const;

    const page_tools& m_tools;
    const std::function<void(int)> m_take;
    rect m_form{};
    std::array<text_field, field_count> m_fields;
    doing m_doing;
    menu_button m_menu;
    bool m_open = false, m_running = false, m_can = false;
    float m_turn = 0; // of the ring while it runs
    int m_wrong = -1; // the field that the fault belongs to
    std::wstring m_fault;
    std::vector<float> m_wave;
};

} // namespace segno
