#pragma once

#include "draw/cover_cache.h"
#include "draw/spring.h"
#include "segno/service.h"
#include "ui/post_box.h"

#include <map>
#include <memory>

namespace segno {

// The covers of all pages. A page asks for one each time it draws; the first time that asks Segno, and the picture fades in when it
// has come. What is not wanted any more when it is its turn, because a list has scrolled on, is not waited for.
//
// UI thread only; belongs to the frame.
class pictures {
public:
    pictures(painter& p, service& s, std::shared_ptr<post_box> box) : m_paint(p), m_segno(s), m_box(std::move(box)) {}

    // Between BeginDraw and EndDraw. side: how wide it is drawn. Until the right size is there, another one that is.
    struct picture {
        ID2D1Bitmap1* bits = nullptr; // for this drawing only
        float seen = 1;               // on its way in: 0 to 1
        bool failed = false;          // it could not be had
    };
    picture find(const cover_id& id, float side);

    float step(passed t); // as in spring.h
    void drawn();         // after every frame
    void try_again();     // what could not be had is asked for again

    static int size_for(float pixels); // one of the few sizes that are asked for: so resizing seldom loads anything

private:
    struct question {
        std::shared_ptr<const void> life = std::make_shared<char>(); // ends the question with itself
        bool wanted = true, failed = false;
    };
    void ask(const cover_id& id, int size, const std::string& key);

    painter& m_paint;
    service& m_segno;
    const std::shared_ptr<post_box> m_box;
    cover_cache m_cache;
    std::map<std::string, question> m_questions;
    std::map<std::string, float> m_coming;
};

} // namespace segno
