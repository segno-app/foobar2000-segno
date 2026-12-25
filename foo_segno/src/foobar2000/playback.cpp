#include "foobar2000/playback.h"

#include "foobar2000/song_path.h"
#include "foobar2000/the_service.h"
#include "segno/queue_order.h"

namespace {

using segno::player;

constexpr GUID guid_our_playlist = {0x2b7d9c14, 0x60ae, 0x4f3d, {0x8a, 0x1b, 0xe5, 0x0c, 0x47, 0x92, 0xd3, 0x6e}};

struct count_in {
    explicit count_in(int& n) : count(n) { ++count; }
    ~count_in() { --count; }
    count_in(const count_in&) = delete;
    int& count;
};

class lock : public playlist_lock {
public:
    bool query_items_add(t_size, const pfc::list_base_const_t<metadb_handle_ptr>&, const bit_array&) override {
        return the_playback().is_ours();
    }
    bool query_items_reorder(const t_size*, t_size) override { return false; }
    bool query_items_remove(const bit_array&, bool) override { return the_playback().is_ours(); }
    bool query_item_replace(t_size, const metadb_handle_ptr&, const metadb_handle_ptr&) override { return false; }
    bool query_playlist_rename(const char*, t_size) override { return false; }
    bool query_playlist_remove() override { return the_playback().is_ours(); }
    bool execute_default_action(t_size) override {
        if (the_playback().is_ours()) return false; // our own start: foobar2000 goes on with it
        fb2k::inMainThread([] { the_service().play_here(); });
        return true;
    }
    void on_playlist_index_change(t_size to) override { the_playback().on_playlist_moved(to); }
    void on_playlist_remove() override { the_playback().on_playlist_removed(); }
    void get_lock_name(pfc::string_base& out) override { out = "Segno"; }
    void show_ui() override {}
    t_uint32 get_filter_mask() override {
        return filter_add | filter_remove | filter_reorder | filter_replace | filter_rename | filter_remove_playlist |
               filter_default_action;
    }
};

std::vector<t_playback_queue_item> queue_now() {
    pfc::list_t<t_playback_queue_item> all;
    playlist_manager::get()->queue_get_contents(all);
    return {all.get_ptr(), all.get_ptr() + all.get_count()};
}
bool is_a_song_of_ours(const t_playback_queue_item& item) { return read_song_path(item.m_handle->get_path()).start != 0; }

metadb_handle_ptr handle_of(uint64_t start) {
    const auto facts = the_service().songs().find(start);
    return metadb::get()->handle_create(to_song_path(start, facts ? facts->song_id : "").c_str(), 0);
}

class callbacks : public play_callback_static {
public:
    unsigned get_flags() override {
        return flag_on_playback_starting | flag_on_playback_new_track | flag_on_playback_stop | flag_on_playback_seek |
               flag_on_playback_pause | flag_on_volume_change;
    }
    void on_playback_starting(playback_control::t_track_command c, bool) override { the_playback().on_starting(c); }
    void on_playback_new_track(metadb_handle_ptr track) override { the_playback().on_new_track(track->get_path()); }
    void on_playback_stop(playback_control::t_stop_reason why) override { the_playback().on_stop(why); }
    void on_playback_seek(double seconds) override { the_playback().on_seek(seconds); }
    void on_playback_pause(bool on) override { the_playback().on_pause(on); }
    void on_playback_time(double) override {}
    void on_playback_edited(metadb_handle_ptr) override {}
    void on_playback_dynamic_info(const file_info&) override {}
    void on_playback_dynamic_info_track(const file_info&) override {}
    void on_volume_change(float) override {
        if (auto* s = the_service_if_made()) s->volume_changed();
    }
};
FB2K_SERVICE_FACTORY(callbacks);

} // namespace

playback& the_playback() {
    static playback p;
    return p;
}

void playback::outside(std::function<void()> f) {
    if (m_inside) fb2k::inMainThread(std::move(f));
    else f();
}
void playback::outside_of_this(std::function<void()> f) {
    outside([this, f = std::move(f), of = m_count] {
        if (of == m_count) f();
    });
}
void playback::start(uint64_t start, int64_t ms) {
    outside([=, this] { do_start(start, ms); });
}
void playback::follow(uint64_t start) {
    outside([=, this] { do_follow(start); });
}
void playback::seek(int64_t ms) {
    outside([=, this] { do_seek(ms); });
}
void playback::pause() {
    outside([this] { do_pause(true); });
}
void playback::hold() {
    outside([this] { take_users(); });
}
void playback::stop() {
    outside_of_this([this] { do_stop(); });
}
void playback::resume(int64_t ms) {
    outside([=, this] {
        if (!playback_control::get()->is_playing()) return do_start(m_open, ms);
        constexpr int64_t same = 100;
        if (m_opening || std::abs(place() - ms) > same) do_seek(ms);
        do_pause(false);
    });
}

int64_t playback::place() const {
    if (m_opening || m_from) return m_from;
    return std::llround(playback_control::get()->playback_get_position() * 1000);
}

bool playback::make_playlist() {
    if (m_playlist != SIZE_MAX) return true;
    auto api = playlist_manager_v2::get();
    m_playlist = api->create_playlist("Segno", SIZE_MAX, api->get_playlist_count());
    if (m_playlist == SIZE_MAX) return false;
    api->playlist_set_property_int(m_playlist, guid_our_playlist, uint32_t{1});
    api->playlist_lock_install(m_playlist, new service_impl_t<lock>());
    return true;
}

void playback::do_start(uint64_t start, int64_t ms) {
    const count_in ours(m_ours);
    if (!make_playlist()) return;
    auto api = playlist_manager::get();
    ++m_count;
    take_ours();
    take_users();
    m_follow.reset();
    api->playlist_clear(m_playlist);
    api->playlist_add_items(m_playlist, pfc::list_single_ref_t<metadb_handle_ptr>(handle_of(start)), pfc::bit_array_false());
    m_items = {start};
    m_open = start;
    m_opening = true;
    m_from = ms;
    m_paused = false;
    m_sought = -1;
    api->playlist_execute_default_action(m_playlist, 0); // plays it, and leaves the playlist that the user looks at in front
    if (ms > 0) playback_control::get()->pause(true);    // until it is at its place
    look_on();
}

void playback::arrived() {
    const count_in ours(m_ours);
    auto pc = playback_control::get();
    if (m_opening || !pc->is_playing()) return;
    if (const auto next = std::exchange(m_follow, std::nullopt)) do_follow(*next);
    else give_back();
    if (const int64_t ms = std::exchange(m_from, 0)) {
        m_sought = ms;
        pc->playback_seek(static_cast<double>(ms) / 1000);
    }
    if (pc->is_paused() != m_paused) pc->pause(m_paused);
}

void playback::take_ours() {
    const auto all = queue_now();
    pfc::bit_array_bittable ours(all.size());
    for (size_t i = 0; i < all.size(); ++i) ours.set(i, is_a_song_of_ours(all[i]));
    if (std::ranges::any_of(all, is_a_song_of_ours)) playlist_manager::get()->queue_remove_mask(ours);
}

void playback::take_users() {
    const auto all = queue_now();
    if (all.empty()) return;
    playlist_manager::get()->queue_flush();
    std::ranges::copy_if(all, std::back_inserter(m_users), std::not_fn(is_a_song_of_ours));
}

void playback::give_back() {
    if (m_users.empty()) return;
    auto api = playlist_manager::get();
    const auto all = segno::queue_order(queue_now(), std::exchange(m_users, {}), is_a_song_of_ours);
    api->queue_flush();
    for (const auto& item : all) {
        metadb_handle_ptr there;
        if (api->playlist_get_item_handle(there, item.m_playlist, item.m_item) && there == item.m_handle)
            api->queue_add_item_playlist(item.m_playlist, item.m_item);
        else api->queue_add_item(item.m_handle);
    }
}
void playback::drop_next() {
    m_follow.reset();
    take_ours();
    give_back();
}

void playback::do_follow(uint64_t start) {
    if (m_opening) {
        m_follow = start;
        return;
    }
    if (m_playlist == SIZE_MAX) return;
    const count_in ours(m_ours);
    auto api = playlist_manager::get();
    take_ours();
    pfc::bit_array_bittable old(m_items.size());
    for (size_t i = 0; i < m_items.size(); ++i) old.set(i, m_items[i] != m_open);
    api->playlist_remove_items(m_playlist, old);
    std::erase_if(m_items, [this](uint64_t s) { return s != m_open; });
    if (start) {
        take_users();
        api->playlist_add_items(m_playlist, pfc::list_single_ref_t<metadb_handle_ptr>(handle_of(start)), pfc::bit_array_false());
        m_items.push_back(start);
        api->queue_add_item_playlist(m_playlist, m_items.size() - 1);
    }
    give_back();
}

void playback::do_seek(int64_t ms) {
    if (m_opening || m_from) {
        m_from = ms;
        return;
    }
    const count_in ours(m_ours);
    m_sought = ms;
    playback_control::get()->playback_seek(static_cast<double>(ms) / 1000);
}

void playback::do_pause(bool on) {
    const count_in ours(m_ours);
    m_paused = on;
    if (!on) look_on();
    if (m_opening) return; // arrived() does it
    playback_control::get()->pause(on);
    // A seek empties the output: what was decoded for it is not heard when foobar2000's own Play comes before Segno's leave.
    if (on) do_seek(place());
}

void playback::do_stop() {
    const count_in ours(m_ours);
    m_opening = false;
    m_from = 0;
    playback_control::get()->stop();
    drop_next();
}

void playback::leave() {
    if (m_playlist == SIZE_MAX) return;
    do_stop();
    const count_in ours(m_ours);
    playlist_manager::get()->remove_playlist(m_playlist);
}

void playback::on_starting(playback_control::t_track_command c) {
    if (is_ours()) return;
    const count_in inside(m_inside);
    using by = player::start_by;
    const auto how = c == playback_control::track_command_next || c == playback_control::track_command_rand ? by::next
                     : c == playback_control::track_command_prev                                             ? by::previous
                     : c == playback_control::track_command_resume                                           ? by::foobar2000
                                                                                                             : by::user;
    the_service().player().starting(how);
}

void playback::on_new_track(const char* path) {
    const count_in inside(m_inside);
    const uint64_t start = read_song_path(path).start;
    if (!m_opening) {
        if (start) m_open = start;
    } else if (start == m_open) {
        m_opening = false;
        outside_of_this([this] { arrived(); });
    } else if (!start) { // the user's file came first: place, pause and what follows were meant for ours
        m_opening = false;
        m_from = 0;
        outside_of_this([this] { drop_next(); });
    }
    the_service().player().plays(start);
}

void playback::on_stop(playback_control::t_stop_reason why) {
    if (is_ours() || why == playback_control::stop_reason_starting_another) return;
    const count_in inside(m_inside);
    m_opening = false;
    m_from = 0;
    using by = player::stop_by;
    outside_of_this([this] { drop_next(); }); // or foobar2000's next Play would start it
    // More was to come, so it was Stop After Current.
    const bool more = m_items.size() > 1 && m_items.back() != m_open;
    const by how = why == playback_control::stop_reason_user  ? by::user
                   : why != playback_control::stop_reason_eof ? by::other
                   : more                                     ? by::after_current
                                                              : by::end;
    the_service().player().stopped(how);
}

void playback::on_seek(double seconds) {
    const int64_t ms = std::llround(seconds * 1000);
    if (const int64_t ours = std::exchange(m_sought, -1); ours >= 0 && std::abs(ours - ms) <= 2) return;
    const count_in inside(m_inside);
    the_service().player().sought(ms);
}

void playback::on_pause(bool on) {
    if (is_ours()) return;
    const count_in inside(m_inside);
    m_paused = on;
    the_service().player().paused(on);
}

void playback::look_on() {
    if (!m_timer) m_timer = SetTimer(nullptr, 0, 100, on_timer);
}

void playback::on_timer(HWND, UINT, UINT_PTR, DWORD) {
    auto& p = the_service().player();
    p.look();
    if (!p.plays_segno()) KillTimer(nullptr, std::exchange(the_playback().m_timer, 0));
}

void remove_left_playlist() {
    auto api = playlist_manager_v2::get();
    for (size_t i = api->get_playlist_count(); i-- > 0;) {
        uint32_t ours = 0;
        if (api->playlist_get_property_int(i, guid_our_playlist, ours)) api->remove_playlist(i);
    }
}
