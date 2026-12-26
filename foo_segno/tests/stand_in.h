#pragma once

#include "segno/service.h"

#include <deque>
#include <map>

// A Segno for tests and pictures: invented music, answers that come late, fail or are gone, and a song that plays, on a clock that the
// test moves. It is in the test program only.
class stand_in : public segno::service {
public:
    explicit stand_in(int album_count = 27, bool signed_in = true);

    // Time goes on: the song, and the answers whose time has come.
    void pass(double seconds);
    double delay = 0.02; // seconds until an answer comes
    enum class mood { answers, fails, gone };
    mood library = mood::answers, recent = mood::answers, pictures = mood::answers, waveforms = mood::answers, colours = mood::answers;
    std::map<std::string, segno::window_colors> server_colors;
    // A long list comes in two answers: its beginning, then all of it.
    size_t beginning = 120;
    mood rest = mood::answers;
    double rest_later = 0; // seconds between them
    double played_later = 0; // seconds more until the artists played last come

    // What the pages did: "play a-red 2 0", "seek 1000", "cover red 320".
    std::vector<std::string> done;
    int count(std::string_view start) const;
    void tell(segno::change c);
    std::optional<std::array<float, 4>> sound_levels;
    bool with_foobar_context = false;
    std::vector<segno::foobar_item> last_context;

    std::vector<segno::album> all;
    segno::live now;
    void start(size_t album, int song, int64_t ms, bool playing);
    std::wstring said; // the notice
    std::optional<dislike> can_undo;
    std::vector<segno::earlier_queue> queues;
    segno::outcome saving = segno::outcome::done, deleting = segno::outcome::done; // of the next playlist
    std::vector<segno::playlist> lists;
    segno::connection state;
    bool refused = false; // Segno has signed this computer out
    segno::sign_in_fault fault = segno::sign_in_fault::none; // of the next sign-in

    segno::connection connection() const override { return state; }
    const segno::live& live() const override { return now; }
    int64_t place() const override { return static_cast<int64_t>(m_place); }
    std::wstring notice() const override { return said; }
    std::optional<dislike> notice_undo() const override { return can_undo; }
    const std::vector<segno::earlier_queue>& earlier_queues() const override { return queues; }
    rated_album rated() const override { return m_rated; }
    void listen(life l, std::function<void(segno::change)> f) override { m_listeners.push_back({std::move(l), std::move(f)}); }

    void sign_in(std::wstring address, std::wstring user, std::wstring password, life, std::function<void(segno::sign_in_fault)>) override;
    void cancel_sign_in() override { done.push_back("cancel"); }
    void sign_out() override;
    void ask_to_sign_out() override { done.push_back("ask to sign out"); }
    std::wstring user() const override { return L"Ann"; }
    bool signed_out_there() const override { return refused; }
    void try_again() override { done.push_back("try again"); }

    void albums(segno::album_order, life, segno::done<segno::album_list>) override;
    void shelf(segno::album_order, int count, life, segno::done<segno::album_list>) override;
    void artists(life, segno::done<std::vector<segno::artist>>) override;
    void recent_artists(int count, life, segno::done<std::vector<segno::artist>>) override;
    void playlists(life, segno::done<std::vector<segno::playlist>>) override;
    void album(std::string id, life, segno::done<segno::album_page>) override;
    void artist(std::string id, life, segno::done<segno::artist_page>) override;
    // Names that hold the words. best: the first kind that has any.
    void search(std::wstring, life, segno::done<segno::search_results>) override;
    segno::search_results find_all(const std::wstring& words) const;
    void search_more(std::wstring, segno::result_kind, int offset, int count, life, segno::done<segno::search_results>) override;
    void cover(const segno::cover_id&, int side, life, segno::done<std::vector<uint32_t>>) override;
    void waveform(std::string song_id, life, segno::done<std::vector<float>>) override;
    void window_colors(std::string cover_id, life, segno::done<segno::window_colors>) override;

    void press(button) override;
    void play_here() override { done.push_back("play here"); }
    void seek(int64_t ms) override;
    void jump(size_t index);
    void jump_to(queue_row row) override;
    void remove(std::vector<size_t> rows); // as another device does it
    void play(music, size_t index, int64_t ms) override;
    void play_next(music m) override;
    void append(music m) override;
    void insert_at(source of, queue_gap gap, life, segno::told) override; // also an artist
    void remove_rows(std::vector<queue_row> rows, life, segno::told) override;
    void move_rows(std::vector<queue_row> rows, size_t to, life, segno::told) override;
    void give_up_edit() override;
    void empty(); // nothing is queued
    void play_artist(std::string id, artist_order o, bool mixed) override;
    void play_artist_next(std::string id) override { done.push_back("artist next " + id); }
    void append_artist(std::string id) override { done.push_back("artist append " + id); }
    void shuffle(bool on) override;
    void read_playlist(std::string id, life, segno::done<segno::playlist_page>) override;
    void delete_playlist(std::string id, int64_t version, life, segno::told) override;
    void djs(life, segno::done<std::vector<segno::dj>>) override;
    void new_queue() override { done.push_back("new queue"), empty(); }
    void go_on_with(std::string id) override { done.push_back("go on " + id); }
    void save_queue(std::wstring name, std::string queue_id, life, segno::told) override;
    void play_dj(std::string id) override;
    void skip_album(life, segno::told) override;
    void dislike_album(std::string id, life, segno::told) override;
    void undo(dislike what) override;
    void repeat(enum segno::live::repeat r) override;
    void play_on(std::string device) override; // the music is there after two answers' time
    void rate(std::string album_id, int rating, int was) override;

    float volume() const override { return m_volume; }
    void set_volume(float v) override { m_volume = v; }
    segno::foobar_menus foobar_menus() override;
    std::optional<segno::menu_item> foobar_context_menu(const std::vector<segno::foobar_item>& items) override {
        last_context = items;
        if (!with_foobar_context || items.empty()) return {};
        return segno::menu_item{.words = L"foobar2000", .more = {{.words = L"Properties", .run = [this] { done.push_back("foobar properties"); }}}};
    }
    bool levels(std::array<float, 4>& out) const override {
        if (!sound_levels) return false;
        out = *sound_levels;
        return true;
    }

private:
    struct letter {
        double at;
        life to;
        std::function<void()> give;
    };
    void later(life to, std::function<void()> give);
    template <class T, class F>
    void give(mood m, life to, segno::done<T> f, F make);
    template <class T, class F, class C>
    void give_long(life to, segno::done<T> f, F make, C cut); // cut: leaves only so many
    segno::album* find(std::string_view id);
    void set_song(int row, int64_t ms);
    bool still_there(const std::vector<queue_row>& rows) const;
    void move(std::vector<size_t> rows, size_t to);
    std::vector<segno::song> songs_of(const music& m);
    void put(std::vector<segno::song> songs, size_t at);
    std::vector<segno::album> sorted(segno::album_order o) const;
    std::vector<segno::artist> all_artists() const;

    std::shared_ptr<int> m_alive = std::make_shared<int>();
    double m_time = 0, m_place = 0;
    std::deque<letter> m_letters;
    struct listener {
        life of;
        std::function<void(segno::change)> f;
    };
    std::vector<listener> m_listeners;
    std::vector<segno::song> m_queue; // what now.entries point to
    rated_album m_rated{};
    float m_volume = 0.68f;
};

// The invented music, and its covers as pixels, drawn by Windows' own software device.
const std::vector<segno::album>& invented_albums();
std::vector<segno::song> invented_songs(const segno::album& a);
std::vector<segno::song> playlist_songs(); // of every playlist
std::vector<uint32_t> invented_cover(const std::string& name, int side); // nothing: there is no such picture
