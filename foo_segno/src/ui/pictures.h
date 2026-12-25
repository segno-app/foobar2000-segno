#pragma once

#include "draw/cover.h"
#include "draw/cover_cache.h"
#include "draw/spring.h"
#include "segno/service.h"
#include "ui/post_box.h"

#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace segno {

// What is in the place of a cover.
struct cover_face {
    cover_id cover;
    std::vector<cover_id> four; // covers in the place of one, for a playlist without its own
    bool round = false;         // an artist's
    missing without = missing::music; // what stands there when there is none; not while one is on its way
    bool of_artist() const { return round || without != missing::music; }
    // The same picture, also when it is round here and square there.
    bool operator==(const cover_face& o) const { return cover == o.cover && four == o.four && of_artist() == o.of_artist(); }
};
// The shadow under a large cover; 0 means none.
struct cover_shadow {
    float down = 0, soft = 0;
    bool square = false; // Now Playing's shadow has sharp corners
    bool operator==(const cover_shadow&) const = default;
    bool shown() const { return down > 0 || soft > 0; }
};
// One that stands somewhere on the panel.
struct shown_cover {
    cover_face face;
    rect at;
    tilt by{}; // a large one can lean
    cover_shadow shade{};
};

// The covers of all pages. A page asks for one each time it draws; the first time that asks Segno, and the picture fades in when it
// has come. What is not wanted any more when it is its turn, because a list has scrolled on, is not waited for.
//
// UI thread only; belongs to the frame.
class pictures {
public:
    pictures(painter& p, service& s, std::shared_ptr<post_box> box) : m_paint(p), m_segno(s), m_box(std::move(box)) {}

    static constexpr int opens_page = 472; // the least for a picture that a page opens with, so that it is not blurred there (design guide §4)

    // Between BeginDraw and EndDraw. side: how wide it is drawn; least: the smallest size to ask for. Until the right one is there,
    // another one that is.
    struct picture {
        ID2D1Bitmap1* bits = nullptr; // for this drawing only
        float seen = 1;               // on its way in: 0 to 1
        bool failed = false;          // it could not be had
    };
    picture find(const cover_id& id, float side, int least = 0);

    float step(passed t); // as in spring.h
    void drawn();         // after every frame
    void try_again();     // what could not be had is asked for again

    static int size_for(float pixels); // one of the few sizes that are asked for: so resizing seldom loads anything

    // A cover that flies from page to page (FB-UI-07) starts and ends where one stands, and that place stays empty meanwhile. So all that draw
    // covers tell the place first; false: draw nothing.
    bool stands(const rect& r, const cover_face& face);
    bool left_out(const rect& r, const cover_face& face) const;
    void leave_out(std::optional<shown_cover> one, bool landed = false);
    bool one_flies() const { return m_left_out.has_value(); }
    float marks_seen(const rect& r, const cover_face& face) const; // fades tile badges in after a cover lands
    // The one nearest to this point that has its middle in there, of those that stood on the panel since the last forget_shown() with half of
    // them in sight or more.
    std::optional<shown_cover> like(const cover_face& face, const rect& in, point near_to) const;
    std::optional<shown_cover> in(const rect& r) const { // any one
        for (const auto& one : m_shown)
            if (inside(r, centre(one.at))) return one;
        return {};
    }
    void forget_shown() { m_shown.clear(); }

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
    std::vector<shown_cover> m_shown;
    std::optional<shown_cover> m_left_out;
    std::optional<shown_cover> m_landed;
    float m_landed_seen = 1;
};

} // namespace segno
