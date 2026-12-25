#pragma once

#include "ui/text_field.h"

namespace segno {

// The search in the bar at the top (design guide §7): a text field with the sign for it. It is there while the bar has room for it.
class search_box : public text_field {
public:
    search_box(const page_tools& t, actions a);
    int stops() const override { return width(area()) > 0 ? 1 : 0; }
    void draw(painter& p, const paints& c) override;
    hint tip() const override { return {L"Search (Ctrl+F)", area()}; }
};

} // namespace segno
