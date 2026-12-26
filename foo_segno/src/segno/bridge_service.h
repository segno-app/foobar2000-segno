#pragma once

#include "segno/bridge.h"
#include "segno/covers.h"
#include "segno/kept_sign_in.h"
#include "segno/player.h"
#include "segno/service.h"

#include <nlohmann/json_fwd.hpp>

#include <map>
#include <tuple>

namespace segno {

// What the service needs of foobar2000. UI thread, except where it says otherwise.
class host {
public:
    virtual void later(std::function<void()>) = 0;       // any thread: runs it on the UI thread, in order, never at once
    virtual void problem(const std::string& text) = 0;   // any thread: a line for the console
    virtual float volume() const = 0;                    // as service has them
    virtual void set_volume(float) = 0;
    virtual foobar_menus menus() = 0;
    virtual std::optional<menu_item> context_menu(const std::vector<foobar_item>&) { return {}; }
    virtual bool levels(std::array<float, 4>&) const { return false; }
    // A question that holds up nothing; yes on the UI thread, for OK only. Enter and Esc mean Cancel.
    virtual void ask(const wchar_t* title, const wchar_t* text, std::function<void()> yes) = 0;

protected:
    ~host() = default;
};

struct component_facts {
    std::string version, computer, model;
    bool laptop = false;
    std::filesystem::path folder; // for all that is kept: the sign-in, the core's files, the log
};

// The service of the pages on top of Segno Core, and the player's way to it. One for the whole component, from its first use until
// quit(), whatever panels come and go.
//
// UI thread, except for songs() and open_song().
class bridge_service final : public service {
public:
    // Without functions there is no bridge: it stays signed out, and signing in fails.
    bridge_service(host& h, sound& s, const std::optional<bridge_functions>& f, const component_facts& facts);
    ~bridge_service() override;

    // Gives the music back to Segno and waits for that, longest_ms at most (FB-Q-03). After it nothing is called any more. False: a
    // thread of the bridge still runs, and this object must stay.
    bool quit(uint32_t longest_ms);

    segno::player& player() { return m_player; }
    starts& songs() { return m_starts; } // any thread
    segno_stream* open_song(uint64_t start) { return m_bridge.open_song(start); } // any thread
    const bridge_functions& streams() const { return m_bridge.functions(); }      // any thread
    void volume_changed() { tell(change::volume); }
    void sleeps(); // the computer is about to
    void woke();   // it is back, or its network is

    segno::connection connection() const override { return m_connection; }
    const segno::live& live() const override { return m_live; }
    int64_t place() const override { return m_place.now(); }
    std::wstring notice() const override { return m_notice; }
    std::optional<dislike> notice_undo() const override { return m_undo; }
    const std::vector<earlier_queue>& earlier_queues() const override { return m_earlier; }
    rated_album rated() const override { return m_rated; }
    void listen(life l, std::function<void(change)> f) override;

    void sign_in(std::wstring address, std::wstring user, std::wstring password, life, std::function<void(sign_in_fault)>) override;
    void cancel_sign_in() override;
    void sign_out() override;
    void ask_to_sign_out() override;
    std::wstring user() const override { return m_user; }
    bool signed_out_there() const override { return m_refused_there; }
    void try_again() override;

    void albums(album_order, life, done<album_list>) override;
    void shelf(album_order, int count, life, done<album_list>) override;
    void artists(life, done<std::vector<segno::artist>>) override;
    void recent_artists(int count, life, done<std::vector<segno::artist>>) override;
    void playlists(life, done<std::vector<playlist>>) override;
    void album(std::string id, life, done<album_page>) override;
    void artist(std::string id, life, done<artist_page>) override;
    void read_playlist(std::string id, life, done<playlist_page>) override;
    void djs(life, done<std::vector<dj>>) override;
    void search(std::wstring text, life, done<search_results>) override;
    void search_more(std::wstring text, result_kind, int offset, int count, life, done<search_results>) override;
    void cover(const cover_id&, int side, life, done<std::vector<uint32_t>>) override;
    void waveform(std::string song_id, life, done<std::vector<float>>) override;
    void window_colors(std::string cover_id, life, done<segno::window_colors>) override;

    void press(button) override;
    void play_here() override;
    void seek(int64_t ms) override;
    void play(music, size_t index, int64_t ms) override;
    void play_next(music) override;
    void append(music) override;
    void jump_to(queue_row row) override;
    void remove_rows(std::vector<queue_row> rows, life, told) override;
    void move_rows(std::vector<queue_row> rows, size_t to, life, told) override;
    void insert_at(source of, queue_gap gap, life, told) override;
    void give_up_edit() override;
    void play_artist(std::string id, artist_order, bool shuffle) override;
    void play_artist_next(std::string id) override;
    void append_artist(std::string id) override;

    void new_queue() override;
    void go_on_with(std::string queue_id) override;
    void save_queue(std::wstring name, std::string queue_id, life, told) override;
    void delete_playlist(std::string id, int64_t version, life, told) override;
    void play_dj(std::string id) override;
    void skip_album(life, told) override;
    void dislike_album(std::string id, life, told) override;
    void undo(dislike) override;

    void shuffle(bool) override;
    void repeat(enum live::repeat) override;
    void play_on(std::string device_id) override;
    void rate(std::string album_id, int rating, int was) override;

    float volume() const override { return m_host.volume(); }
    void set_volume(float v) override { m_host.set_volume(v); }
    segno::foobar_menus foobar_menus() override { return m_host.menus(); }
    std::optional<menu_item> foobar_context_menu(const std::vector<foobar_item>& items) override { return m_host.context_menu(items); }
    bool levels(std::array<float, 4>& out) const override;

private:
    using json = nlohmann::json;
    void later(std::function<void()> f); // any thread; nothing runs after quit()
    void tell(change c);
    void tell_later(change c);
    void say(std::wstring notice, std::optional<dislike> undo = {});

    void take(update u);
    void take_live(live_update u);
    void take_songs(songs_update u);
    void take_notice(notice_update n);
    void join(); // the songs into the live queue
    void learn(const std::vector<dj>& all);
    void name_dj(); // of the live queue
    void start(const json& sign_in);
    void forget(); // everything of the account
    void revoke(const std::string& sign_in); // one that nobody wants any more (REQ-SES-03)
    void end_session(bool refused); // refused: by Segno, so there is nothing left to revoke

    // The answer in read()'s form on the UI thread. read runs on the bridge's thread, so that a long list never stops the window
    // (REQ-SPD-03). Nothing is called when another sign-in has come meanwhile.
    template <class T>
    void ask(const json& request, T (*read)(std::string_view), std::function<void(answer<T>, size_t mark)> then);
    template <class T>
    void page(const json& request, T (*read)(std::string_view), life, done<T>);
    template <class T>
    void list(const json& whole, const json& beginning, T (*read)(std::string_view), life, done<T>);

    // What became of a press, or of a request for a change, always and once: when nobody can know it any more it is refused.
    void press(const json& what, life, told);
    void change_there(const json& request, std::function<void(outcome)> then); // on a later turn
    void tell_all_refused();

    // What the long lists were last, to be there at once
    template <class T>
    struct known {
        size_t mark; // of its JSON: tells whether it has changed
        std::shared_ptr<const T> value;
    };
    template <class T>
    using known_lists = std::map<std::string, known<T>>;
    std::tuple<known_lists<album_list>, known_lists<std::vector<segno::artist>>, known_lists<std::vector<playlist>>> m_known;

    host& m_host;
    const std::shared_ptr<std::atomic<bool>> m_open = std::make_shared<std::atomic<bool>>(true); // until quit()
    kept_sign_in m_kept;
    starts m_starts;
    bridge m_bridge;
    segno::player m_player;
    covers m_covers;

    segno::connection m_connection = segno::connection::signed_out;
    std::string m_own_id; // this computer, for Segno. Empty: nobody is signed in
    uint64_t m_session = 0;
    std::wstring m_user;          // who that is, for the menu
    bool m_refused_there = false; // Segno ended the last session
    bool m_signing_out = false;
    struct waiting {
        std::string sign_in;
        std::function<void()> start;
    };
    waiting m_after_sign_out; // a new sign-in that waits for it

    struct waiting_told {
        life whose;
        told then;
    };
    std::map<uint64_t, waiting_told> m_told; // by the number of the press
    std::map<uint64_t, std::function<void(outcome)>> m_changes; // what change_there() waits for
    uint64_t m_change = 0;
    outcome m_why = outcome::refused; // what the last notice said, for the press that failed with it

    segno::live m_live;
    std::vector<earlier_queue> m_earlier;
    std::map<std::string, std::wstring> m_dj_names;
    std::string m_dj_asked; // the one whose name was asked for
    struct disliked_album {
        dislike what;
        std::wstring album, dj;
    };
    std::optional<disliked_album> m_disliking; // the last one: Segno's yes names only the album
    std::optional<dislike> m_undo;             // of the notice
    running_place m_place;
    std::unordered_map<std::string, song> m_songs;
    std::vector<std::string> m_missing;
    std::wstring m_notice;
    rated_album m_rated{};
    struct listener {
        life whose;
        std::shared_ptr<std::function<void(change)>> hears;
    };
    std::vector<listener> m_listeners;
};

} // namespace segno
