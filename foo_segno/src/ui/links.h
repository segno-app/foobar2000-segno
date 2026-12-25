#pragma once

#include "ui/page.h"

namespace segno {

// A line of names, each of which can lead somewhere, for example the artists of an album. Under the mouse a name gets a line.
class links : public part {
public:
    links(const page_tools& t, type font, std::function<void(const credit_part&)> open) : m_tools(t), m_font(font), m_open(std::move(open)) {}
    void show(credit names);
    // The words in the page's colour, or in the secondary ink.
    enum class ink { accent, secondary };
    void colour(ink i) { m_ink = i; }
    void lay(float left, float top, float most, float high); // as wide as its words, but at most this

    void draw(painter& p, const paints& c) override;
    void hover(std::optional<point> at) override { m_pointed = at ? find(*at) : -1; }
    bool press(point at, mouse_press c) override;
    void release(point at) override;
    void cancel() override { m_down = -1; }
    int stops() const override { return static_cast<int>(m_links.size()); }
    bool key(const key_press& k) override;
    spoken told(int stop, int = -1) const override;
    void use(int stop, int = -1) override { m_open(m_names[m_links[static_cast<size_t>(stop)]].of); }

private:
    int find(point at) const;
    rect place_of(int link) const;
    const page_tools& m_tools;
    const type m_font;
    const std::function<void(const credit_part&)> m_open;
    ink m_ink = ink::accent;
    struct name {
        credit_part of;
        float left, right;
    };
    std::vector<name> m_names;
    std::vector<size_t> m_links; // those that lead somewhere
    int m_pointed = -1, m_down = -1;
};

} // namespace segno
