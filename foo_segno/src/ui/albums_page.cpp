#include "ui/albums_page.h"

#include "look/measures.h"
#include "ui/album_view.h"
#include "ui/facts.h"
#include "ui/menus.h"
#include "ui/playing.h"

#include <cmath>

namespace segno {

using namespace measure;

constexpr const wchar_t* order_names[] = {L"Recently added", L"Recent releases", L"Best new", L"Recently played", L"Title"}; // as in album_order

albums_page::albums_page(const page_tools& t)
    : m_tools(t), m_tabs(*this),
      m_covers(t, {.gap = new_gap, .most = new_most, .words = true},
          {.open = [this](size_t i) { m_tools.open(std::make_unique<album_view>(m_tools, m_list.albums[i])); },
              .play = [this](size_t i) { play_or_go_on(m_tools.segno, m_list.albums[i]); },
              .menu_of = [this](size_t i) { return album_menu(m_tools, m_list.albums[i]); }}),
      m_trouble(t, [this] { load(); }) {
    consist_of({&m_tabs});
    load();
}

void albums_page::load() {
    m_failed = false;
    const album_order order = m_tools.memory.order;
    m_tools.segno.albums(order, alive(), m_tools.answers<album_list>(alive(), [this, order](answer<album_list> a) {
        if (order != m_tools.memory.order) return; // another one was chosen meanwhile
        if (a.value) {
            m_list = std::move(*a.value);
            m_loaded = true;
        } else if (!m_loaded) {
            m_list = {}; // it may be that of another order
            m_failed = true;
            m_trouble.failed(false, L"your albums");
        }
        show();
    }));
}

void albums_page::changed(change c) {
    if (c == change::library || (c == change::connection && m_failed)) load();
    if (c != change::rating) return;
    const auto& rated = m_tools.segno.rated();
    for (album& a : m_list.albums)
        if (a.id == rated.id) a.rating = rated.rating;
    show();
}

void albums_page::show() {
    m_covers.show(tiles_of(m_list.albums, true), m_list.headings);
    if (m_loaded && m_list.albums.empty()) m_trouble.say(L"No albums yet.");
    if (m_list.albums.empty()) consist_of({&m_tabs, &m_trouble});
    else consist_of({&m_tabs, &m_covers});
    lay();
}

void albums_page::place(const rect& r) {
    part::place(r);
    lay();
}

void albums_page::lay() {
    const rect& r = area();
    if (width(r) <= 0) return;
    const float left = r.left + margin, right = r.right - margin;
    m_tabs.lay(left - section_side, r.top + tabs_top);
    m_count = {m_tabs.area().right + page_top, m_tabs.area().top, right, m_tabs.area().bottom};
    const float y = m_tabs.area().bottom + page_top;
    m_trouble.lay(left, y, right - left);
    m_scroll.place({left, r.top, right, r.bottom}, y + m_covers.lay(left, y, right - left) + margin - r.top);
}

void albums_page::draw_words(painter& p, const paints& c) {
    if (m_list.albums.empty()) return;
    const auto words = count_of(static_cast<int>(m_list.albums.size()), L"album");
    if (p.text_width(type::body, words) <= width(m_count)) p.text(type::body, words, m_count, c.ink_secondary, side::right);
}

albums_page::tabs::tabs(albums_page& a) : buttons(std::size(order_names)), of(a) {
    for (const auto* name : order_names) words.push_back(std::ceil(a.m_tools.paint.text_width(type::strong, name)));
}

void albums_page::tabs::lay(float left, float top) {
    float x = left;
    for (size_t i = 0; i < words.size(); ++i) {
        m_buttons[i].at = at(x, top, words[i] + 2 * section_side, button);
        x += width(m_buttons[i].at);
    }
    place({left, top, x, top + button});
}

void albums_page::tabs::draw(painter& p, const paints& c) {
    for (int i = 0; i < stops(); ++i) draw_tab(p, c, i, order_names[i], i == static_cast<int>(of.m_tools.memory.order));
}

void albums_page::tabs::pressed(int index) {
    auto memory = of.m_tools.memory;
    if (memory.order == static_cast<album_order>(index)) return;
    memory.order = static_cast<album_order>(index);
    of.m_tools.remember(memory);
    of.m_loaded = false; // the old list stays until there is an answer
    of.m_scroll.go(0);
    of.load();
}

} // namespace segno
