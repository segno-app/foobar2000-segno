#include "ui/volume.h"

#include "look/measures.h"

namespace segno {

using namespace measure;

bool volume::press(point at, mouse_press) {
    drag(at);
    return true;
}

void volume::drag(point at) { m_tools.segno.set_volume(std::clamp((at.x - area().left) / std::max(1.f, width(area())), 0.f, 1.f)); }

bool volume::key(const key_press& k) {
    if (!k.plain() || (k.code != VK_LEFT && k.code != VK_RIGHT)) return false;
    by(k.code == VK_RIGHT ? 0.05f : -0.05f);
    return true;
}

void volume::draw(painter& p, const paints& c) {
    const rect line = at(area().left, centre(area()).y - volume_line / 2, width(area()), volume_line);
    p.box(line, volume_line / 2, c.volume_rest);
    if (const float at = m_tools.segno.volume() * width(line); at > 0)
        p.box({line.left, line.top, line.left + std::max(at, volume_line), line.bottom}, volume_line / 2, c.volume);
    if (stop() == 0) p.edge(grown(line, 5), corner, focus_line, c.ink);
}

} // namespace segno
