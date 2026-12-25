#include "segno/player.h"

namespace segno {
namespace {

constexpr auto press_counts = std::chrono::seconds(10);
constexpr auto place_every = std::chrono::seconds(1);
constexpr auto read_is_slow = std::chrono::milliseconds(500);

} // namespace

void player::command(const player_command& c, clock::time_point now) {
    using enum player_command::does;
    switch (c.what) {
    case load: return player::load(c, now);
    case next: {
        if (!m_start) return;
        const uint64_t before = std::exchange(m_next, c.next ? c.next->start : 0);
        if (c.next) m_starts.order(*c.next, false);
        if (m_ours) {
            m_starts.allow(m_opened, m_next);
            m_sound.follow(m_next);
            // foobar2000 decodes ahead: a seek to where it is throws away what it has of the song that is not wanted any more.
            if (before && before != m_next && m_starts.has_given_sound(before)) m_sound.seek(m_sound.place());
        }
        return tell(segno_next_is, m_next);
    }
    case seek:
        if (!m_start) return;
        if (std::exchange(m_sought, std::nullopt) != c.ms) {
            if (m_ours) {
                m_sound.seek(c.ms);
            } else { // foobar2000 left the song, for its Previous, and Segno stays in it
                m_ours = true;
                m_opened = m_start;
                m_seen = false;
                m_starts.allow(m_start, m_next);
                m_sound.start(m_start, c.ms);
                m_sound.follow(m_next);
            }
        }
        m_place = c.ms;
        return tell(segno_place, m_start, static_cast<uint64_t>(c.ms));
    case stop: {
        m_start = 0;
        const bool ours = m_ours;
        let_go();
        if (ours) m_sound.stop(); // a file of the user's own plays on
        return;
    }
    case fade_out: // The fade is foobar2000's own, if the user has set one. The song stays open, so that it can go on at once (REQ-SND-10).
        m_start = m_next = 0;
        m_starts.allow(0, 0);
        if (m_ours) m_sound.pause();
        return;
    case nothing: return;
    }
}

void player::load(const player_command& c, clock::time_point now) {
    // FB-PLY-04 asks for the start's reason, which Segno Core does not tell. Until it does, a file of the user's own gives way only to
    // what may have been pressed here just now: a Play On from another device fails like a Play there.
    const bool pressed = m_pressed && now - *m_pressed <= press_counts;
    m_pressed.reset();
    if (m_own && !pressed) {
        m_refused = true;
        return tell(segno_no_output, c.current->start, static_cast<uint64_t>(c.ms));
    }
    const bool is_open = m_ours && !m_start && m_current.song_id == c.current->song_id && m_current.gain_db == c.current->gain_db &&
                         m_starts.fate_of(m_opened) == starts::fate::fine;
    m_starts.order(*c.current, c.fades_in);
    if (c.next) m_starts.order(*c.next, false);
    if (is_open && c.fades_in) m_starts.fade(m_opened);
    m_current = *c.current;
    m_start = c.current->start;
    m_next = c.next ? c.next->start : 0;
    if (!is_open) {
        m_opened = m_start;
        m_seen = false;
    }
    m_ours = true;
    m_own = m_heard = false;
    m_sought.reset();
    m_starting.reset();
    m_place = c.ms;
    m_told = now;
    m_starts.allow(m_opened, m_next);
    if (is_open) m_sound.resume(c.ms);
    else m_sound.start(m_opened, c.ms);
    m_sound.follow(m_next);
    tell(segno_next_is, m_next);
}

void player::let_go() {
    m_ours = false;
    m_starts.allow(0, 0);
}

void player::starting(start_by how) {
    m_starting = how;
    if (!m_ours) {
        if (how == start_by::user) m_pressed.reset(); // what was pressed here before is not wanted any more
        return;
    }
    if (how != start_by::next && how != start_by::previous) return m_starts.allow(0, 0); // plays() says what it is
    // foobar2000's Next and Previous are Segno's (FB-PLY-02), and it says which song comes.
    let_go();
    m_sound.stop();
    if (how == start_by::previous) m_core.press(press::previous, 0);
    else m_core.press(m_core.can_go_next() ? press::next : press::pause, 0);
}

void player::refused(uint64_t start, clock::time_point now) {
    if (m_starts.allowed(start)) return; // it was ordered just now
    const bool by_user = std::exchange(m_starting, std::nullopt) == start_by::user;
    // A paused song, opened anew for another output; or a next one that is not wanted any more, which must not end the user's file.
    if ((m_ours || m_own) && !by_user) return;
    let_go();
    m_sound.stop();
    if (!by_user) return;
    // The user started our playlist.
    pressed_here(now);
    m_core.press(press::play_here, 0);
}

void player::plays(uint64_t start) {
    const bool by_itself = !std::exchange(m_starting, std::nullopt);
    if (!start) {
        // After the last song foobar2000 goes on with what the user has put into its queue.
        if (by_itself && plays_segno() && !m_next && m_starts.has_finished(m_opened) && !ended_badly()) end();
        m_own = true;
        m_pressed.reset();
        const bool played = std::exchange(m_start, 0) != 0;
        if (m_ours) m_sound.follow(0); // or foobar2000 takes our next song after this file
        let_go();
        if (played) m_core.press(press::pause_here, 0); // FB-PLY-03
        return;
    }
    m_own = false;
    if (!plays_segno()) return;
    if (start == m_opened) {
        if (!std::exchange(m_seen, true) || !m_starts.has_finished(start)) return;
        // foobar2000 repeats it, because that is the order the user has set. Segno's is another.
        m_sound.stop();
        return end();
    }
    // One that was replaced after foobar2000 had it: it gave no sound, and the right one comes at once, or the end.
    if (!m_starts.allowed(start)) return;
    if (ended_badly()) return;
    heard();
    const uint64_t from = std::exchange(m_start, start);
    m_opened = start;
    m_next = 0;
    m_heard = false;
    m_seen = true;
    m_place = 0;
    m_starts.allow(start, 0);
    if (const auto f = m_starts.find(start)) m_current = {start, f->song_id, f->is_flac, f->gain_db};
    tell(segno_advanced, from, start); // when it is not the right one, the core loads that
    ended_badly(); // foobar2000 also says that a song plays which it could not open
}

void player::paused(bool on, clock::time_point now) {
    if (!m_ours) return;
    if (on) {
        if (m_start) m_core.press(press::pause, 0);
        return;
    }
    if (!m_start) m_sound.pause(); // silent anyway, but foobar2000 should not look as if it played
    pressed_here(now);
    m_core.press(press::play, 0);
}

void player::sought(int64_t ms) {
    if (!m_ours) return;
    if (m_start) m_sought = ms;
    m_core.press(press::seek, ms);
}

bool player::ended_badly() {
    const auto fate = m_starts.fate_of(m_opened);
    if (fate == starts::fate::fine) return false;
    const uint64_t start = std::exchange(m_start, 0);
    if (m_ours) m_sound.stop();
    let_go();
    tell(fate == starts::fate::broke ? segno_broken : segno_unplayable, start, static_cast<uint64_t>(m_place));
    return true;
}

void player::stopped(stop_by how) {
    m_own = false;
    if (!std::exchange(m_ours, false)) return;
    const uint64_t opened = m_opened;
    if (!m_start || how == stop_by::other) return let_go();
    if (how == stop_by::user) {
        let_go();
        return m_core.press(press::pause, 0);
    }
    if (ended_badly()) return;
    let_go();
    if (!m_heard && m_place == 0 && !m_starts.has_given_sound(opened)) return tell(segno_unplayable, std::exchange(m_start, 0));
    heard();
    // Without a gap to the next one: foobar2000 also stops there when it could not open that. Then the core takes it out (REQ-SND-07).
    const bool next_is_fine = m_starts.fate_of(m_next) == starts::fate::fine;
    if (how == stop_by::after_current && next_is_fine) return m_core.press(press::pause, 0);
    end();
}

void player::end() {
    heard();
    let_go();
    tell(segno_ended, std::exchange(m_start, 0));
}

void player::heard() {
    if (!std::exchange(m_heard, true)) tell(segno_sounding, m_start);
}

void player::look(clock::time_point now) {
    if (!plays_segno()) return;
    if (m_next && m_held != m_next && m_starts.fate_of(m_next) != starts::fate::fine) {
        m_held = m_next;
        m_sound.hold(); // the core decides what comes instead, not foobar2000's queue
    }
    const int64_t place = m_sound.place();
    const bool moved = place > m_place;
    if (moved && !m_heard) heard();
    else if (now - m_told < place_every) return;
    if (moved) tell(segno_place, m_start, static_cast<uint64_t>(place));
    else if (m_starts.waits_for(m_opened, now) >= read_is_slow) tell(segno_waiting, m_start);
    m_place = place;
    m_told = now;
}

} // namespace segno
