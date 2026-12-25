#include "ui/queues.h"

#include "look/measures.h"
#include "ui/cover_picture.h"
#include "ui/facts.h"
#include "ui/playing.h"

#include <cmath>
#include <set>

namespace segno {

using namespace measure;

flyout_look queues_look() { return {.head = L"Queues", .wide = queues_wide, .row = queues_row, .end = queues_strip}; }

// Played ones are faint. The one it goes on in has a ring, and a bar for how far it got.
static void draw_strip(painter& p, const paints& c, pictures& covers, const earlier_queue& q, const rect& r) {
    const auto from = static_cast<size_t>(std::max(0, q.shown_from)), to = std::min(q.albums.size(), static_cast<size_t>(std::max(0, q.shown_to)));
    const bool alone = from == 0 && to == 1;
    p.cut(r);
    float x = r.left;
    for (size_t i = from; i < to && x < r.right; ++i, x += strip_cover + strip_gap) {
        const auto& one = q.albums[i];
        const rect cover = at(x, centre(r).y - strip_cover / 2, strip_cover, strip_cover);
        const bool here = !q.finished && static_cast<int>(i) == q.resume;
        {
            const painter::moved faint(p, q.finished || static_cast<int>(i) < q.resume ? played_album : 1, 0, 0);
            draw_picture(p, c, cover, covers, {one.cover});
        }
        if (!here) continue;
        if (!alone) p.edge(grown(cover, 2), 6, 1.5f, c.ink_button);
        if (one.song_count < 2) continue;
        const rect track = at(cover.left, cover.bottom + 4, strip_cover, 2);
        p.box(track, 1, c.track);
        if (q.done > 0) p.box({track.left, track.top, track.left + strip_cover * std::min(1.f, static_cast<float>(q.done) / static_cast<float>(one.song_count)), track.bottom}, 1, c.ink_button);
    }
    // The menu's own ground comes over it step by step where it goes on.
    constexpr float step = 2;
    const auto fade = [&](float full, float reach) {
        for (float d = 0; d < std::abs(reach); d += step) {
            const painter::moved part(p, 1 - (d + step / 2) / std::abs(reach), 0, 0);
            const float left = reach > 0 ? full + d : full - d - step;
            p.box({left, r.top, left + step, r.bottom}, 0, c.over);
        }
    };
    if (from > 0) fade(r.left, strip_before);
    if (to < q.albums.size()) fade(r.right, -strip_after);
    p.uncut();
}

flyout_content queues_of(const page_tools& t, std::function<void()> save) {
    auto& s = t.segno;
    const live& l = s.live();
    flyout_content all;
    for (const earlier_queue& q : s.earlier_queues()) {
        const bool now = q.id == l.queue_id, plays = now && l.state == live::state::playing;
        flyout_row row{.id = q.id, .words = q.title.empty() ? L"Queue" : q.title, .below = plays ? L"now" : q.played_at ? gone_by(q.played_at, std::time(nullptr), true) : L" "};
        row.run = [&s, id = q.id, now] { if (!now) s.go_on_with(id); };
        row.lit = now;
        if (now) row.sign = playing_sign(l), row.sign_words = playing_words(l), row.sign_away = device_of(l).has_value(); // the words say the device too
        else if (q.played_by) row.below_sign = device_sign(*q.played_by), row.tip = q.device.empty() ? L"This PC" : q.device;
        row.end = [&covers = t.covers, q](painter& p, const paints& c, const rect& r) { draw_strip(p, c, covers, q, r); };
        all.rows.push_back(std::move(row));
    }
    constexpr wchar_t plus = 0xE710, list = 0xE8FD;
    const auto command = [&](const wchar_t* words, const wchar_t* keys, wchar_t sign_of, std::function<void()> run) {
        if (l.entries.empty()) run = {};
        const bool on = static_cast<bool>(run);
        all.commands.push_back({.id = std::string(1, static_cast<char>(L'0' + all.commands.size())), .words = words, .aside = keys, .run = std::move(run),
            .picture = [sign_of, on](painter& p, const paints& c, const rect& r) { p.icon(sign_of, centre(r), sign, on ? c.ink_button : c.ink_off); }});
    };
    command(L"New queue", L"Ctrl+Backspace", plus, [&s] { s.new_queue(); });
    command(L"Save as playlist…", L"Ctrl+S", list, std::move(save));
    return all;
}

// ---- Saving -----------------------------------------------------------------------------------------------------------

std::wstring name_for(const live& l, std::time_t now) {
    std::vector<std::wstring> names;
    for (const auto& e : l.entries)
        if (e.song && !e.song->album_name.empty() && std::ranges::find(names, e.song->album_name) == names.end()) names.push_back(e.song->album_name);
    if (names.size() == 1) return names[0];
    if (names.size() == 2) return names[0] + L", " + names[1];
    if (names.size() > 2) return names[0] + L" + " + std::to_wstring(names.size() - 1) + L" more";
    std::tm day{};
    localtime_s(&day, &now);
    wchar_t words[40]{};
    std::wcsftime(words, std::size(words), L"Queue %Y-%m-%d", &day);
    return words;
}

std::optional<question> save_queue(const page_tools& t) {
    const live& l = t.segno.live();
    if (l.entries.empty()) return {};
    std::set<std::string> albums;
    int64_t length = 0;
    for (const auto& e : l.entries) {
        if (!e.album_id.empty()) albums.insert(e.album_id);
        if (e.song) length += e.song->duration;
    }
    const std::wstring line = joined({albums.empty() ? L"" : count_of(static_cast<int>(albums.size()), L"album"), count_of(static_cast<int>(l.entries.size()), L"song"), long_length(length)});
    return question{.title = L"Save queue as playlist", .lines = {line}, .button = L"Save", .field = L"Name", .text = name_for(l, std::time(nullptr)),
        .run = [&s = t.segno, id = l.queue_id](std::wstring name, service::life to, told then) { s.save_queue(std::move(name), id, std::move(to), std::move(then)); },
        .fault = [](outcome why) { return why == outcome::no_answer ? L"Segno does not answer. The playlist is not saved." : L"Segno could not save the playlist."; }};
}

} // namespace segno
