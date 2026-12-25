#pragma once

#include "segno/model.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <string_view>
#include <variant>

namespace segno {

enum class change {
    connection,
    live,    // the queue, the song, playing or paused; not the place that moves on
    colour,  // of the window
    library, // what a visible page shows may be different: ask for it again
    rating,  // rated() has the album
    notice,  // notice() has the line for the user
    volume,  // volume() is different
    queues,  // earlier_queues() is different
};

// Nothing, when it did not work: gone is true when Segno does not have it any more, false when asking again can help.
template <class T>
struct answer {
    std::optional<T> value;
    bool gone = false;
};
template <class T>
using done = std::function<void(answer<T>)>;

// What came of an edit of the live queue: done, and then live() has it already, or why not; changed: it is not any more what the user saw.
// The line for the user comes as a notice. It always comes, so that nothing waits for ever.
enum class outcome { done, changed, no_answer, refused };
using told = std::function<void(outcome)>;

// All that pages can do with Segno. The component has one, on top of the bridge, for all panels; tests bring their own.
//
// UI thread only, and every function given to it is called there, never before the call it was given to has returned. Whoever asks
// gives its part::alive(): when that is gone, so is the question, and nothing is called.
class service {
public:
    using life = std::weak_ptr<const void>;
    virtual ~service() = default;

    // ---- What is so now
    virtual segno::connection connection() const = 0;
    virtual const segno::live& live() const = 0; // until the next change::live
    virtual int64_t place() const = 0;           // in the song, at this moment
    virtual std::optional<accent> colour() const = 0;
    virtual std::wstring notice() const = 0;
    struct dislike { std::string dj_id, album_id; };
    virtual std::optional<dislike> notice_undo() const { return {}; } // the notice says that this was done, and Undo takes it back
    virtual const std::vector<earlier_queue>& earlier_queues() const {
        static const std::vector<earlier_queue> none;
        return none;
    }
    struct rated_album {
        std::string id;
        int rating;
    };
    virtual rated_album rated() const = 0;
    virtual void listen(life, std::function<void(change)>) = 0;

    // ---- Sign-in
    virtual void sign_in(std::wstring address, std::wstring user, std::wstring password, life, std::function<void(sign_in_fault)>) = 0;
    virtual void cancel_sign_in() = 0; // the function of sign_in() is not called any more
    virtual void sign_out() = 0; // at once: main_menu() asks the user first
    virtual bool signed_out_there() const { return false; } // Segno refused the sign-in, the user did not sign out
    virtual void try_again() = 0;

    // ---- The library. What is known already is answered at once, on the next turn, and once more if it has changed. Of the long lists
    // the beginning comes first, then the whole. No failure comes after a value.
    virtual void albums(album_order, life, done<album_list>) = 0;
    virtual void shelf(album_order, int count, life, done<album_list>) = 0;
    virtual void artists(life, done<std::vector<artist>>) = 0;
    virtual void playlists(life, done<std::vector<playlist>>) = 0;
    virtual void album(std::string id, life, done<album_page>) = 0;
    virtual void artist(std::string id, life, done<artist_page>) = 0;
    virtual void read_playlist(std::string /*id*/, life, done<playlist_page> then) { then({}); }
    virtual void djs(life, done<std::vector<dj>> then) { then({}); }
    virtual void search(std::wstring text, life, done<search_results>) = 0;
    // More of one kind, from this one on; 100 at most.
    virtual void search_more(std::wstring /*text*/, result_kind, int /*offset*/, int /*count*/, life, done<search_results>) {}

    // The picture's pixels, square (BGRA, premultiplied), `side` wide: read, decoded and scaled on a worker.
    virtual void cover(const cover_id&, int side, life, done<std::vector<uint32_t>>) = 0;
    // 200 loudness values from 0 to 1, for the song that plays. Gone: it has none. While Segno still works them out no answer comes.
    virtual void waveform(std::string song_id, life, done<std::vector<float>>) = 0;

    // ---- What the user does. What comes of it is a change, or a notice.
    enum class button { play, pause, next, previous };
    virtual void press(button) = 0;
    virtual void play_here() = 0;
    virtual void seek(int64_t ms) = 0;
    virtual void jump(size_t index) = 0; // in the live queue
    struct album_id { std::string id; };
    struct playlist_id { std::string id; };
    struct song_ids { std::vector<std::string> ids; };
    using music = std::variant<album_id, playlist_id, song_ids>;
    virtual void play(music, size_t index = 0, int64_t ms = 0) = 0; // in place of the live queue
    virtual void play_next(music) = 0;
    virtual void append(music) = 0;
    virtual void insert(music, size_t at) = 0;
    virtual void remove(std::vector<size_t> rows) = 0;
    virtual void move(std::vector<size_t> rows, size_t to) = 0; // the first of them is at `to` afterwards

    // The same edits with what the user saw: when the list has become another one there, nothing is done.
    struct queue_row {
        size_t index;
        std::string song_id;
        bool operator==(const queue_row&) const = default;
    };
    virtual void jump_to(queue_row row) {
        if (still_there({row})) jump(row.index);
    }
    virtual void remove_rows(std::vector<queue_row> rows, life, told then) {
        if (!still_there(rows)) return then(outcome::changed);
        remove(indices_of(rows));
        then(outcome::done);
    }
    virtual void move_rows(std::vector<queue_row> rows, size_t to, life, told then) {
        if (!still_there(rows)) return then(outcome::changed);
        move(indices_of(rows), to);
        then(outcome::done);
    }
    // Music dropped into the gap before the row `at`, between these two songs as the user saw them; empty: there is none.
    struct artist_id { std::string id; };
    using source = std::variant<album_id, playlist_id, song_ids, artist_id>;
    struct queue_gap {
        size_t at;
        std::string before, after;
        bool operator==(const queue_gap&) const = default;
    };
    virtual void insert_at(source of, queue_gap gap, life, told then) {
        const auto& now = live().entries;
        const auto is = [&](size_t row, const std::string& id) { return row < now.size() ? now[row].song_id == id : id.empty(); };
        if (!is(gap.at, gap.after) || (gap.at ? !is(gap.at - 1, gap.before) : !gap.before.empty())) return then(outcome::changed);
        if (std::holds_alternative<artist_id>(of)) return then(outcome::refused);
        std::visit([&](auto& one) { if constexpr (!std::is_same_v<std::decay_t<decltype(one)>, artist_id>) insert(one, gap.at); }, of);
        then(outcome::done);
    }
    // An artist's albums, by year, the newest one, or the best rated.
    enum class artist_order { discography, newest, best };
    virtual void play_artist(std::string /*id*/, artist_order, bool /*shuffle*/) {}
    virtual void play_artist_next(std::string /*id*/) {}
    virtual void append_artist(std::string /*id*/) {}

    // Of the whole queue.
    virtual void new_queue() {}                       // an empty one
    virtual void go_on_with(std::string /*queue_id*/) {} // an earlier one, where it stopped
    virtual void save_queue(std::wstring /*name*/, std::string /*queue_id*/, life, told then) { then(outcome::refused); } // as a new playlist; no notice

    // changed: it is not this version any more, and nothing was deleted. One that is gone already is done.
    virtual void delete_playlist(std::string /*id*/, int64_t /*version*/, life, told then) { then(outcome::refused); }

    // While a DJ plays. told: once another album plays.
    virtual void play_dj(std::string /*id*/) {}
    virtual void skip_album(life, told then) { then(outcome::refused); }
    virtual void dislike_album(std::string /*id*/, life, told then) { then(outcome::refused); } // skips it too
    virtual void undo(dislike) {}

    virtual void shuffle(bool) = 0;
    virtual void repeat(enum live::repeat) = 0;
    virtual void play_on(std::string device_id) = 0;
    virtual void rate(std::string album_id, int rating, int was) = 0;

    // The colour of the page in front, for Segno Core: nothing while it loads or when it has none.
    virtual void showing(const cover_id&, std::optional<accent>) = 0;
    virtual void showing_playing() = 0; // Now Playing, or a page without a colour of its own
    virtual void showing_loading() = 0;

    // ---- foobar2000
    virtual float volume() const = 0; // 0 to 1, as its own slider shows it
    virtual void set_volume(float) = 0;
    virtual void preferences() = 0;
    virtual void main_menu(int x, int y) = 0; // at a place on the screen: Sign Out while somebody is signed in, and foobar2000's whole menu

protected:
    bool still_there(const std::vector<queue_row>& rows) const {
        const auto& now = live().entries;
        return std::ranges::all_of(rows, [&](const queue_row& r) { return r.index < now.size() && now[r.index].song_id == r.song_id; });
    }
    static std::vector<size_t> indices_of(const std::vector<queue_row>& rows) {
        std::vector<size_t> all;
        for (const auto& r : rows) all.push_back(r.index);
        return all;
    }
};

} // namespace segno
