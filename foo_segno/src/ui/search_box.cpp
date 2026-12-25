#include "ui/search_box.h"

#include "look/measures.h"

namespace segno {

using namespace measure;

search_box::search_box(const page_tools& t, actions a) : text_field(t, L"Search", L"Search", false, std::move(a)) { m_letters_from = search_letters; }

void search_box::draw(painter& p, const paints& c) {
    const rect& r = area();
    if (width(r) <= 0) return;
    constexpr wchar_t glass = 0xE721;
    const bool on = here();
    p.box(r, corner, on ? c.field_here : c.field);
    p.edge(r, corner, 1, c.field_edge);
    if (on) p.box({r.left + 1, r.bottom - 2, r.right - 1, r.bottom}, 0, c.accent);
    p.icon(glass, {r.left + search_letters / 2, centre(r).y}, sign_back, c.ink_secondary);
    take_colours(c);
}

} // namespace segno
