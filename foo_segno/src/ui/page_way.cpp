#include "ui/page_way.h"

namespace segno {

page_look* page_way::leaving(int page) {
    auto& all = m_looks.all();
    for (size_t i = all.size(); i-- > 0 && !all[i].grows();)
        if (all[i].to.page == page) return &all[i].to;
    return nullptr;
}

void page_way::open(page_look next, point from, pace in, page_look left) {
    front() = std::move(left);
    if (auto* const gone = leaving(next.page)) {
        *gone = std::move(next);
        for (auto& one : m_looks.all())
            if (&one.to == gone) m_looks.turn_back(one, in);
    } else m_looks.begin(std::move(next), from, in);
}

void page_way::back(page_look before, point to, pace out, page_look left) {
    front() = std::move(left);
    auto& all = m_looks.all();
    for (size_t i = all.size(); i-- > 0;) {
        if (!all[i].grows()) continue;
        size_t under = i;
        while (under-- > 0 && !all[under].grows()) {}
        page_look& below = under < i ? all[under].to : m_looks.under();
        if (below.page == all[i].to.page) { // in other colours: they go as one
            below = std::move(all[i].to);
            all.erase(all.begin() + static_cast<ptrdiff_t>(i));
            continue;
        }
        below = std::move(before);
        return m_looks.turn(all[i], out);
    }
    m_looks.uncover(std::move(before), to, out);
}

void page_way::jump(page_look now) {
    m_looks.finish();
    front() = std::move(now);
}

void page_way::finish() {
    m_looks.finish();
    front().picture.Reset();
    front().again = false;
}

bool page_way::step(passed t) {
    if (!m_looks.step(t)) front().again = false;
    return moves();
}

const page_look& page_way::at(point p, const rect& all) const {
    const auto& c = m_looks.all();
    for (size_t i = c.size(); i-- > 0;)
        if (std::hypot(p.x - c[i].from.x, p.y - c[i].from.y) < c[i].radius(all)) return c[i].to;
    return m_looks.under();
}

bool page_way::can_draw(unsigned device) {
    bool whole = !moves() || std::exchange(m_device, device) == device;
    m_device = device;
    const auto there = [&](const page_look& l) { return &l == &front() || l.picture; };
    whole &= there(m_looks.under());
    for (const auto& one : m_looks.all()) whole &= there(one.to);
    return whole;
}

void page_way::draw(painter& p, const rect& all, const std::function<void(const circle*)>& front) const {
    const auto draw_one = [&](const page_look& l, const circle* c) {
        if (&l == &this->front()) return front(c);
        const point from = c ? c->from : centre(all);
        const float most = reach(from, all), radius = c ? c->radius(all) : most + 1;
        p.picture_within(l.picture.Get(), from, radius);
        if (!c || l.again) return;
        p.cut(l.words);
        p.lost_to(l.colours.ground, from, radius, most);
        p.uncut();
    };
    draw_one(m_looks.under(), nullptr);
    for (const auto& one : m_looks.all()) draw_one(one.to, &one);
}

} // namespace segno
