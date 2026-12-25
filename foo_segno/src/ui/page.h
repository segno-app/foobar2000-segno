#pragma once

#include "draw/cover_cache.h"
#include "ui/part.h"
#include "ui/post_box.h"

namespace segno {

// A page of the frame. UI thread only; the page stack owns it.
class page : public part {
public:
    // The colours of the frame while this page is shown. May change at any time, for example when an album's have arrived.
    virtual album_colours colours() const { return standard_album; }
};

// What a page can be made with. It is valid as long as the frame, so as long as any page; only the box may be passed on to other
// threads.
struct page_tools {
    painter& paint; // for uploads to the covers
    cover_cache& covers;
    std::shared_ptr<post_box> box;
    std::function<void(std::unique_ptr<page>)> open; // another page, on top of the one that is shown
};

} // namespace segno
