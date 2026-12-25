#pragma once

#include "ui/page.h"

namespace segno {

// An album's five stars (REQ-QUE-09). A click on the star that is the rating takes it away; the arrow keys change it by one.
class stars : public part {
public:
    explicit stars(const page_tools& t) : m_tools(t) {}
    // Of which album. While nothing is known there are none.
    void show(std::string album_id, int rating);
    int rating() const { return m_rating; }
    static float wide();
    static void draw_rating(painter& p, const paints& c, const rect& r, int rating); // only shown

    float step(passed) override { return never; }
    void draw(painter& p, const paints& c) override;
    void hover(std::optional<point> at) override { m_pointed = at ? star_at(*at) : 0; }
    bool press(point at, mouse_press c) override;
    void release(point at) override;
    void cancel() override { m_down = 0; }
    int stops() const override { return m_album.empty() ? 0 : 1; }
    bool key(const key_press& k) override;
    spoken told(int stop, int row = -1) const override;
    void set(int, double rating) override { rate(static_cast<int>(rating + 0.5)); }

private:
    int star_at(point at) const; // 1 to 5
    void rate(int rating);
    const page_tools& m_tools;
    std::string m_album;
    int m_rating = 0, m_pointed = 0, m_down = 0;
};

} // namespace segno
