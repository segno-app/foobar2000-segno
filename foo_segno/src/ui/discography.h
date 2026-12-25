#pragma once

#include "draw/highlight.h"
#include "ui/buttons.h"
#include "ui/composite.h"
#include "ui/marked_cover.h"
#include "ui/page.h"

namespace segno {

// An artist's albums as rows under a heading for each kind, or in one list by year: the year, the cover with its marks, the title and
// the length (REQ-BRW-05). A click opens an album, ▶ on its cover plays it. For the keyboard it is one stop, and the arrow keys go from album to album.
//
// UI thread only; a member of discography.
class release_rows : public part {
public:
    struct actions {
        std::function<void(const album&)> open, play;
        std::function<menu(const album&)> menu_of; // FB-UI-05
    };
    release_rows(const page_tools& t, actions a) : m_tools(t), m_do(std::move(a)) {}

    struct order {
        bool newest_first, by_year; // by year: all in one list
    };
    void show(std::vector<album> albums, const std::vector<segno::release>& sections, order o); // in each section they come with the oldest first
    size_t count() const { return m_albums.size(); }
    float lay(float left, float top, float width); // gives its height. Plates stand out on both sides

    void draw(painter& p, const paints& c) override;
    float step(passed t) override { return std::min(m_hover.step(t), m_light.step(t)); }
    void hover(std::optional<point> at) override;
    hint tip() const override;
    bool press(point at, mouse_press c) override;
    void drag(point at) override { m_drag.drag(at, m_tools); }
    void release(point at) override;
    void cancel() override { m_pressed = {}, m_drag.over(); }
    menu menu_at(std::optional<point> at) override;
    int stops() const override { return m_albums.empty() ? 0 : 1; }
    rect focus_place() const override;
    bool key(const key_press& k) override;
    spoken told(int stop, int row = -1) const override; // the rows are the lines
    void use(int, int row = -1) override;
    void choose(int, int row) override;

private:
    struct line {
        int album = -1; // -1: a heading
        segno::release of;
        const wchar_t* words = nullptr; // the heading's
        int count = 0;                  // and its number of albums
        float top = 0;  // from the top of the list
    };
    rect place_of(size_t line) const;
    rect cover_place(size_t line) const;
    const album& album_of(size_t line) const { return m_albums[static_cast<size_t>(m_lines[line].album)]; }
    cover_hover::target find(point at) const;
    void add(const wchar_t* words, const std::vector<int>& these, const std::vector<segno::release>& sections, const std::string& chosen);
    void go(int from, int by); // to the next line that is an album
    std::wstring second_line(size_t line) const;
    void draw_row(painter& p, const paints& c, size_t line) const;

    const page_tools& m_tools;
    const actions m_do;
    std::vector<album> m_albums;
    std::vector<line> m_lines;
    size_t m_chosen = 0; // the line that has the keyboard, never a heading
    bool m_by_year = false;
    cover_hover m_hover{true};
    highlight m_light;
    cover_hover::target m_pressed;
    drag_start m_drag;
};

// These rows, with the button for their order beside the first heading, in a place of their own that scrolls.
class discography : public composite {
public:
    discography(const page_tools& t, release_rows::actions a);
    void show(std::vector<album> albums, std::vector<segno::release> sections);
    void place(const rect& area) override; // the plates stand out of it on both sides

private:
    struct order_button : buttons {
        explicit order_button(discography& d) : buttons(1), of(d) {}
        float lay(float right, float middle); // gives where it begins
        void draw(painter& p, const paints& c) override;
        void pressed(int) override;
        std::wstring word() const { return of.m_tools.memory.newest_first ? L"Newest first" : L"Oldest first"; }
        std::wstring name_of(int) const override { return L"Order: " + word(); }
        std::wstring words_of(int) const override { return L"Oldest first / Newest first"; }
        discography& of;
    };
    void sort();
    const page_tools& m_tools;
    std::vector<album> m_albums;
    std::vector<segno::release> m_sections;
    order_button m_order;
    release_rows m_rows;
};

} // namespace segno
