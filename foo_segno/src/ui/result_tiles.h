#pragma once

#include "ui/page.h"

#include <string>
#include <vector>

namespace segno {

// Artists or albums that a search found: a small picture with name and line beside it, in up to three columns (design guide §6). For
// the keyboard it is one stop, and the arrow keys go from one to the next.
//
// UI thread only; belongs to its page, which owns what the tiles stand for.
class result_tiles : public part {
public:
    struct result {
        std::string id;
        cover_id picture;
        std::wstring name, line;
    };
    struct actions {
        std::function<void(size_t)> open;
        std::function<menu(size_t)> menu_of; // FB-UI-05
        std::function<dragged(size_t)> drag_of;
    };
    result_tiles(const page_tools& t, bool round, actions a) : m_tools(t), m_round(round), m_do(std::move(a)) {}

    void show(std::vector<result> all, bool best); // best: Enter opens the first one, which has a box
    static size_t columns(float width);
    float lay(float left, float top, float width); // gives its height

    void draw(painter& p, const paints& c) override;
    void hover(std::optional<point> at) override { m_pointed = at ? find(*at) : -1; }
    bool press(point at, mouse_press) override;
    void drag(point at) override { m_drag.drag(at, m_tools); }
    void release(point at) override;
    void cancel() override { m_pressed = -1, m_drag.over(); }
    menu menu_at(std::optional<point> at) override;
    int stops() const override { return m_all.empty() ? 0 : 1; }
    rect focus_place() const override { return place_of(m_chosen); }
    bool key(const key_press& k) override;
    spoken told(int stop, int row = -1) const override;
    void use(int, int row = -1) override;
    void choose(int, int row) override { m_chosen = static_cast<size_t>(row); }

private:
    rect place_of(size_t index) const;
    int find(point at) const;

    const page_tools& m_tools;
    const bool m_round; // artists
    const actions m_do;
    std::vector<result> m_all;
    size_t m_columns = 1, m_chosen = 0;
    float m_wide = 0; // of one
    int m_pointed = -1, m_pressed = -1;
    bool m_best = false;
    drag_start m_drag;
};

// What Enter in the search box opens stands in this box.
void draw_best(painter& p, const paints& c, const rect& r, bool pointed);
constexpr const wchar_t* opens_with_enter = L"opens with Enter"; // and a screen reader says this (design guide §6)

} // namespace segno
