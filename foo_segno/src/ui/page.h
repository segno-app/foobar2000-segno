#pragma once

#include "look/measures.h"
#include "segno/service.h"
#include "ui/composite.h"
#include "ui/dragging.h"
#include "ui/menu.h"
#include "ui/pictures.h"
#include "ui/post_box.h"
#include "ui/question.h"

#include <functional>
#include <optional>
#include <tuple>

namespace segno {

// A page of the frame. UI thread only; the page stack owns it.
class page : public composite {
public:
    // Whose colours the page has: an album's or an artist's page those of its own picture. None: it is neutral (FB-UI-02). May change at any time.
    virtual cover_id coloured_by() const { return {}; }
    // The colours that Segno already sent on this page's object (§6.9), if any.
    virtual std::optional<window_colors> coloured_with() const { return {}; }
    // The page is in front again, after another one. What it shows may have changed meanwhile.
    virtual void shown() {}
    // Whether the page's own Windows child controls (such as a filter field) may be open over the panel.
    virtual void active(bool) {}
    virtual void changed(change) {} // while it is in front
    // Its large cover, where it stands on the panel, if at least half of it is in sight (FB-UI-07).
    virtual std::optional<shown_cover> large() const { return {}; }

protected:
    std::optional<shown_cover> large_at(const rect& r, cover_face face, tilt by, cover_shadow shade = {measure::shade_down, measure::shade_soft}) const {
        const rect there = on_panel(r);
        if (there.bottom - area().top < height(there) / 2) return {};
        return shown_cover{std::move(face), there, by, shade};
    }
};

// What is remembered between two starts.
struct frame_memory {
    bool queue_open = false; // FB-UI-04
    float queue_width = 0;   // 0: the usual width
    bool details_folded = false;                       // on the pages of all albums and artists
    segno::album_order order = album_order::added;     // of all albums (REQ-BRW-03)
    bool newest_first = false;                         // on every artist's page (REQ-BRW-05)
    bool operator==(const frame_memory&) const = default;
};

// What a page can be made with. It is valid as long as the frame, so as long as any page; only the box may be passed on to other
// threads.
struct page_tools {
    painter& paint; // for the widths of words
    pictures& covers;
    service& segno;
    std::shared_ptr<post_box> box;
    HWND window; // for Windows' own controls and menus; null in tests without one
    const frame_memory& memory;
    std::function<void(const frame_memory&)> remember;
    std::function<void(std::unique_ptr<page>)> open; // another page, on top of the one that is shown
    std::function<void(dragged)> drag;               // the mouse carries this from now on, until it is let go
    std::function<void(question)> ask;               // in a dialog over everything
    std::function<void(menu, rect)> show_menu;       // of the button at this place of the panel
    std::function<void(std::string)> forget_playlist; // it was deleted: its page goes
    std::function<void(bool dislike)> leave_album;    // the one that a DJ plays
    const bool& leaving_album;                       // until the DJ has gone on it cannot be asked again
    service::life alive;                             // the frame's, for what goes on without the page that began it
    std::function<bool()> by_year;                   // whether an artist's albums are one list by year (FB-UI-12)
    std::function<void(part&, int)> focus_stop;      // puts the keyboard on this stop of a page (e.g. a clicked child text field)

    // For the functions that the service calls: it does so outside of the window's messages. The box brings them in, so that the
    // time before them has passed for all that moves, and a frame comes after them.
    template <class... A>
    std::function<void(A...)> arrives(service::life to, std::function<void(A...)> f) const {
        return [box = box, to = std::move(to), f = std::move(f)](A... a) {
            box->post(to, [f, got = std::make_tuple(std::move(a)...)]() mutable { std::apply(f, std::move(got)); });
        };
    }
    template <class T>
    done<T> answers(service::life to, std::function<void(answer<T>)> f) const { return arrives<answer<T>>(std::move(to), std::move(f)); }
};

} // namespace segno
