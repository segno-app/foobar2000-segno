#include "segno/bridge_service.h"
#include "segno/words.h"
#include "test.h"

#include <nlohmann/json.hpp>

#include <chrono>
#include <fstream>

#include <windows.h>
// after windows.h
#include <objbase.h>

using namespace segno;
using namespace std::chrono_literals;
using nlohmann::json;

// The service between a bridge and a foobar2000 of the test.
namespace {

namespace fs = std::filesystem;

struct asked {
    uint64_t number;
    json what;
};
struct fake_bridge {
    segno_callbacks to{};
    json config, sign_in;
    std::vector<asked> requests;
    std::vector<json> presses;
    std::vector<int32_t> events;
    bool closed = false;

    void update(const json& j) { to.update(to.context, j.dump().c_str()); }
    void command(const json& j) { to.player(to.context, j.dump().c_str()); }
    void answer(uint64_t number, int32_t status, const json& j = {}, const std::vector<uint8_t>& bytes = {}) {
        const std::string text = j.dump();
        const bool is_json = status == segno_ok && bytes.empty();
        to.answer(to.context, number, status, is_json ? text.c_str() : nullptr, bytes.empty() ? nullptr : bytes.data(), bytes.size());
    }
    asked last() const { return requests.empty() ? asked{} : requests.back(); }
};
fake_bridge* fake = nullptr; // of the test that runs
segno_bridge* handle() { return reinterpret_cast<segno_bridge*>(fake); }

const bridge_functions functions{
    .open =
        [](const char* config, const segno_callbacks* to) {
            fake->config = json::parse(config);
            fake->to = *to;
            return handle();
        },
    .close = [](segno_bridge*, uint32_t) { return fake->closed = true; },
    .start =
        [](segno_bridge*, const char* sign_in) {
            fake->sign_in = json::parse(sign_in);
            return true;
        },
    .request =
        [](segno_bridge*, uint64_t number, const char* what) {
            fake->requests.push_back({number, json::parse(what)});
            return true;
        },
    .press =
        [](segno_bridge*, const char* what) {
            fake->presses.push_back(json::parse(what));
            return uint64_t{fake->presses.size()};
        },
    .player_event =
        [](segno_bridge*, int32_t kind, uint64_t, uint64_t) {
            fake->events.push_back(kind);
            return true;
        },
    .stream_open = [](segno_bridge*, uint64_t) -> segno_stream* { return nullptr; },
    .stream_size = [](segno_stream*) { return int64_t{-1}; },
    .stream_read = [](segno_stream*, uint8_t*, size_t) { return int64_t{-1}; },
    .stream_seek = [](segno_stream*, uint64_t) { return false; },
    .stream_cancel = [](segno_stream*) {},
    .stream_close = [](segno_stream*) {},
};

struct quiet : sound {
    int stops = 0, starts = 0;
    void start(uint64_t, int64_t) override { ++starts; }
    void follow(uint64_t) override {}
    void hold() override {}
    void seek(int64_t) override {}
    void pause() override {}
    void resume(int64_t) override {}
    void stop() override { ++stops; }
    int64_t place() const override { return 0; }
};

struct fake_host : host {
    std::mutex lock;
    std::vector<std::function<void()>> waiting;
    std::vector<std::string> problems;
    void later(std::function<void()> f) override {
        const std::lock_guard held(lock);
        waiting.push_back(std::move(f));
    }
    void problem(const std::string& text) override {
        const std::lock_guard held(lock);
        problems.push_back(text);
    }
    float volume() const override { return 1; }
    void set_volume(float) override {}
    foobar_menus menus() override { return {}; }
    std::wstring question;
    std::function<void()> yes;
    void ask(const wchar_t* title, const wchar_t*, std::function<void()> f) override {
        question = title;
        yes = std::move(f);
    }
    bool turn() { // all that is posted, and what that posts
        bool any = false;
        while (true) {
            std::vector<std::function<void()>> now;
            {
                const std::lock_guard held(lock);
                now.swap(waiting);
            }
            if (now.empty()) return any;
            any = true;
            for (auto& f : now) f();
        }
    }
    bool until(const std::function<bool()>& so) { // for what a worker does
        for (int i = 0; i < 500 && !so(); ++i)
            if (!turn()) std::this_thread::sleep_for(10ms);
        return so();
    }
};

const json signed_in{{"address", "https://music.example:7440"}, {"token", "made-up"}, {"serverId", "se"}, {"serverName", "Music"},
                     {"userId", "us"},                          {"userName", "Ann"},  {"deviceId", "de_here"}};

struct stage {
    fs::path folder = fs::temp_directory_path() / ("segno-test-" + std::to_string(GetCurrentProcessId()));
    fake_bridge bridge;
    fake_host out;
    quiet player;
    std::shared_ptr<int> alive = std::make_shared<int>();
    std::unique_ptr<bridge_service> segno;
    std::vector<change> changes;

    explicit stage(bool has_sign_in = true) {
        std::error_code ignored;
        fs::remove_all(folder, ignored);
        fake = &bridge;
        if (has_sign_in) kept_sign_in(folder).write(signed_in.dump());
        open();
    }
    ~stage() {
        segno.reset();
        std::error_code ignored;
        fs::remove_all(folder, ignored);
        fake = nullptr;
    }
    void open() {
        segno.reset();
        segno = std::make_unique<bridge_service>(out, player, functions, component_facts{"1.0", "Study", "", false, folder});
        segno->listen(alive, [this](change c) { changes.push_back(c); });
        out.turn();
        changes.clear();
    }
    void update(const json& j) {
        bridge.update(j);
        out.turn();
    }
    void answer(int32_t status, const json& j = {}) {
        bridge.answer(bridge.last().number, status, j);
        out.turn();
    }
    bool heard(change c) const { return std::ranges::find(changes, c) != changes.end(); }
};

json live_json(const std::vector<std::string>& items, int current, json here = nullptr, const char* holder = "de_here") {
    return {{"type", "live"},
            {"activePlayer", {{"deviceId", holder}, {"deviceName", "Kitchen"}, {"expiresAt", "2026-12-22T04:01:10.000Z"}}},
            {"queue",
             {{"id", "qu"},
              {"name", nullptr},
              {"items", items},
              {"albumIds", std::vector<std::string>(items.size(), "al")},
              {"currentIndex", current},
              {"state", "playing"},
              {"shuffle", false},
              {"repeat", "off"},
              {"now",
               {{"songId", items[static_cast<size_t>(current)]},
                {"title", "One"},
                {"artistName", "Ann"},
                {"artistId", "ar"},
                {"albumId", "al"},
                {"albumName", "First"},
                {"year", 2024},
                {"cover", {{"id", "co"}, {"generated", false}}},
                {"durationMs", 60000},
                {"albumRating", 3}}}}},

            {"playOn", json::array()},
            {"place", {{"ms", 1000}, {"running", true}, {"durationMs", 60000}}},
            {"here", here},
            {"canGoNext", true},
            {"canGoBack", true}};
}
json song_json(const char* id, const char* title) {
    return {{"id", id}, {"title", title}, {"albumId", "al"}, {"albumName", "First"}, {"artistName", "Ann"}, {"albumArtistName", "Ann"},
            {"credit", {{{"text", "Ann"}, {"artistId", "ar"}}}}, {"track", 1}, {"disc", 1}, {"year", 2024}, {"durationMs", 50000},
            {"cover", nullptr}, {"file", {{"suffix", "flac"}}}};
}
json load_json(int start, const char* why = "asked") {
    return {{"do", "load"},
            {"why", why},
            {"current", {{"start", start}, {"songId", "so_1"}, {"suffix", "flac"}, {"gainDb", -3.5}}},
            {"next", nullptr},
            {"ms", 0},
            {"fadesIn", false}};
}

// A picture as Windows' own format: rows of BGRA from the bottom up
std::vector<uint8_t> bitmap_file(int w, int h, const std::vector<uint32_t>& pixels) {
    std::vector<uint8_t> out(54 + pixels.size() * 4);
    const auto put = [&](size_t at, uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i) out[at + static_cast<size_t>(i)] = static_cast<uint8_t>(v >> (8 * i));
    };
    out[0] = 'B', out[1] = 'M';
    put(2, static_cast<uint32_t>(out.size()), 4), put(10, 54, 4), put(14, 40, 4);
    put(18, static_cast<uint32_t>(w), 4), put(22, static_cast<uint32_t>(h), 4), put(26, 1, 2), put(28, 32, 2);
    for (size_t i = 0; i < pixels.size(); ++i) put(54 + i * 4, pixels[i], 4);
    return out;
}
constexpr uint32_t red = 0xFFFF0000, green = 0xFF00FF00;

} // namespace

TEST(a_kept_sign_in_starts_the_core, "a kept sign-in starts, its file is unreadable, and the install id stays (REQ-SES-01, FB-SES-04)") {
    stage s;
    CHECK(s.bridge.sign_in == signed_in && s.segno->connection() == connection::connecting);
    std::ifstream in(s.folder / "sign-in", std::ios::binary);
    const std::string kept(std::istreambuf_iterator<char>(in), {});
    CHECK(!kept.empty() && kept.find("made-up") == kept.npos);
    in.close();
    const json id = s.bridge.config["installId"];
    CHECK(id.get<std::string>().size() == 36);
    s.open();
    CHECK(s.bridge.config["installId"] == id);
}

TEST(a_copied_profile_is_another_computer, "a sign-in that Windows cannot decrypt is dropped, with the install id (FB-SES-04)") {
    stage s;
    const json id = s.bridge.config["installId"];
    s.segno.reset();
    std::ofstream(s.folder / "sign-in", std::ios::binary) << "from another computer";
    s.bridge.sign_in = {};
    s.open();
    CHECK(s.bridge.sign_in.is_null() && s.segno->connection() == connection::signed_out);
    CHECK(s.bridge.config["installId"] != id && !fs::exists(s.folder / "sign-in"));
}

TEST(a_sign_in_that_cannot_be_read_now_stays, "a sign-in that another program has open stays, and so does the install id (FB-SES-04)") {
    stage s;
    const json id = s.bridge.config["installId"];
    s.segno.reset();
    const HANDLE other = CreateFileW((s.folder / "sign-in").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(other != INVALID_HANDLE_VALUE);
    s.open();
    CHECK(s.segno->connection() == connection::signed_out && s.bridge.config["installId"] == id);
    CloseHandle(other);
    s.open();
    CHECK(s.segno->connection() == connection::connecting && s.bridge.sign_in == signed_in);
}
TEST(signing_in, "a sign-in says what is wrong, and a right one is kept and starts (REQ-SES-01)") {
    stage s(false);
    std::vector<sign_in_fault> faults;
    const auto sign_in = [&] {
        s.segno->sign_in(L"music.example", L"ann", L"wrong", s.alive, [&](sign_in_fault f) { faults.push_back(f); });
    };
    sign_in();
    CHECK((s.bridge.last().what == json{{"ask", "signIn"}, {"address", "music.example"}, {"user", "ann"}, {"password", "wrong"}}));
    s.answer(segno_wrong_credentials);
    sign_in();
    s.answer(segno_no_answer);
    CHECK((faults == std::vector{sign_in_fault::wrong_credentials, sign_in_fault::no_answer}) && !fs::exists(s.folder / "sign-in"));
    sign_in();
    s.segno->cancel_sign_in();
    s.answer(segno_wrong_credentials);
    CHECK(faults.size() == 2);
    sign_in();
    s.answer(segno_ok, signed_in);
    CHECK(faults.back() == sign_in_fault::none && s.bridge.sign_in == signed_in && s.segno->connection() == connection::connecting);
    CHECK(kept_sign_in(s.folder).read() == signed_in.dump());
}

TEST(a_sign_in_given_up_is_revoked, "a sign-in that nobody waits for any more does not start, and its token is revoked (REQ-SES-03)") {
    const json revoke{{"ask", "revoke"}, {"address", signed_in["address"]}, {"token", signed_in["token"]}};
    {
        stage s(false);
        int faults = 0;
        s.segno->sign_in(L"a", L"b", L"c", s.alive, [&](sign_in_fault) { ++faults; });
        s.segno->cancel_sign_in();
        s.answer(segno_ok, signed_in);
        CHECK(faults == 0 && s.bridge.sign_in.is_null() && s.bridge.last().what == revoke && !fs::exists(s.folder / "sign-in"));
    }
    stage s(false); // given up between the answer and the next turn
    s.segno->sign_in(L"a", L"b", L"c", s.alive, [](sign_in_fault) {});
    s.bridge.answer(s.bridge.last().number, segno_ok, signed_in);
    s.segno->cancel_sign_in();
    s.out.turn();
    CHECK(s.bridge.sign_in.is_null() && s.bridge.last().what == revoke);
}

TEST(a_sign_in_given_up_while_the_old_one_ends, "a sign-in that waits for a sign-out can be given up too (REQ-SES-03)") {
    stage s;
    s.segno->sign_out();
    const uint64_t out = s.bridge.last().number;
    s.bridge.sign_in = {};
    s.segno->sign_in(L"a", L"b", L"c", s.alive, [](sign_in_fault) {});
    s.answer(segno_ok, signed_in);
    s.segno->cancel_sign_in();
    CHECK(s.bridge.last().what["ask"] == "revoke");
    s.bridge.answer(out, segno_ok, {{"revoked", true}});
    s.out.turn();
    CHECK(s.bridge.sign_in.is_null() && s.segno->connection() == connection::signed_out);
}

TEST(signing_out_stops_the_sound, "a sign-out stops the song, and a start from before it does not sound afterwards (REQ-SES-03)") {
    stage s;
    s.bridge.command(load_json(1));
    s.out.turn();
    CHECK(s.player.starts == 1 && s.segno->songs().allowed(1));
    s.bridge.command(load_json(2)); // on its way
    s.segno->sign_out();
    CHECK(s.player.stops == 1 && !s.segno->songs().allowed(1));
    s.out.turn();
    CHECK(s.player.starts == 1 && !s.segno->songs().allowed(2));
}

TEST(sign_out_asks, "Sign out asks first, and the menu knows whom it is for (REQ-SES-03)") {
    stage s;
    CHECK(s.segno->user() == L"Ann");
    s.segno->ask_to_sign_out();
    CHECK(s.out.question == words::sign_out_title && s.segno->connection() == connection::connecting && s.bridge.requests.empty());
    s.out.yes();
    s.out.turn();
    CHECK(s.segno->connection() == connection::signed_out && s.bridge.last().what["ask"] == "signOut");
}

TEST(a_late_yes_signs_nobody_else_out, "a Yes to Sign Out is for the sign-in that was asked about (REQ-SES-03)") {
    stage s;
    s.segno->ask_to_sign_out();
    s.update({{"type", "connection"}, {"state", "signedOut"}}); // Segno was faster
    s.answer(segno_ok, {{"revoked", false}});
    s.out.yes();
    s.out.turn();
    CHECK(s.segno->signed_out_there() && s.bridge.requests.size() == 1);
    s.segno->sign_in(L"a", L"b", L"c", s.alive, [](sign_in_fault) {});
    s.answer(segno_ok, signed_in);
    s.out.yes();
    s.out.turn();
    CHECK(s.segno->connection() == connection::connecting && s.bridge.last().what["ask"] == "signIn");
}

TEST(signing_out, "a sign-out deletes the sign-in at once, revokes it, and says when that failed (REQ-SES-03)") {
    stage s;
    s.segno->sign_out();
    CHECK(!fs::exists(s.folder / "sign-in") && s.segno->connection() == connection::signed_out);
    CHECK((s.bridge.last().what == json{{"ask", "signOut"}}));
    // A new sign-in that is faster than the end of the old one waits for it.
    const uint64_t out = s.bridge.last().number;
    s.bridge.sign_in = {};
    s.segno->sign_in(L"a", L"b", L"c", s.alive, [](sign_in_fault) {});
    s.answer(segno_ok, signed_in);
    CHECK(s.bridge.sign_in.is_null());
    s.bridge.answer(out, segno_ok, {{"revoked", false}});
    s.out.turn();
    CHECK(s.bridge.sign_in == signed_in && s.heard(change::notice) && s.segno->notice() == words::token_may_be_valid);
}

TEST(segno_refuses_the_token, "a refused token is deleted, without a word about it being valid (REQ-SES-04)") {
    stage s;
    s.update(live_json({"so_1"}, 0));
    s.update({{"type", "connection"}, {"state", "signedOut"}});
    CHECK(s.segno->connection() == connection::signed_out && !fs::exists(s.folder / "sign-in") && s.segno->live().entries.empty());
    CHECK((s.bridge.last().what == json{{"ask", "signOut"}}) && s.segno->signed_out_there());
    s.answer(segno_ok, {{"revoked", false}});
    CHECK(s.segno->notice().empty());
    s.update(live_json({"so_1"}, 0)); // late, of the old session
    CHECK(s.segno->live().entries.empty());
    s.segno->sign_in(L"a", L"b", L"c", s.alive, [](sign_in_fault) {});
    s.answer(segno_ok, signed_in);
    CHECK(!s.segno->signed_out_there());
    s.segno->sign_out();
    CHECK(!s.segno->signed_out_there());
}

TEST(the_live_queue, "the queue gets its songs by id, and its place runs on") {
    stage s;
    s.update(live_json({"so_1", "so_2"}, 0));
    const auto& l = s.segno->live();
    CHECK(l.entries.size() == 2 && !l.entries[0].song && l.here && l.now->title == L"One" && l.now->album_rating == 3);
    s.update({{"type", "songs"}, {"songs", {song_json("so_1", "One")}}, {"missing", {"so_2"}}});
    CHECK(l.entries[0].song && l.entries[0].song->title == L"One" && l.entries[1].missing && s.heard(change::live));
    const int64_t before = s.segno->place();
    std::this_thread::sleep_for(30ms);
    CHECK(before >= 1000 && s.segno->place() > before);
    s.update(live_json({"so_1", "so_2"}, 0, nullptr, "de_other"));
    CHECK(!l.here && l.elsewhere == L"Kitchen");
    s.update({{"type", "rated"}, {"albumId", "al"}, {"rating", 5}});
    CHECK(l.now->album_rating == 5 && s.segno->rated().id == "al" && s.heard(change::rating));
}

TEST(what_plays_here_is_ahead_of_the_queue, "the row and the song are what this computer plays, and no row when the queue lost it") {
    stage s;
    s.update({{"type", "songs"}, {"songs", {song_json("so_1", "One"), song_json("so_2", "Two")}}, {"missing", json::array()}});
    json here{{"index", 3}, {"songId", "so_2"}, {"playing", true}, {"ms", 0}, {"running", false}, {"durationMs", 50000}};
    s.update(live_json({"so_2", "so_1", "so_1", "so_2"}, 1, here));
    const auto& now = s.segno->live().now;
    CHECK(s.segno->live().current == 3 && now->title == L"Two" && now->artist_id == "ar" && s.segno->place() == 0);
    here["index"] = nullptr;
    s.update(live_json({"so_1", "so_1"}, 1, here));
    CHECK(s.segno->live().current == -1 && now->title == L"Two");
}

TEST(a_waveform, "a waveform comes when Segno has it, or the song has none (FB-UI-03)") {
    stage s;
    std::vector<float> values;
    int none = 0, calls = 0;
    const auto ask = [&] {
        s.segno->waveform("so_1", s.alive, [&](answer<std::vector<float>> a) {
            ++calls;
            none += a.gone;
            if (a.value) values = *a.value;
        });
    };
    ask();
    CHECK((s.bridge.last().what == json{{"ask", "waveform"}, {"songId", "so_1"}}));
    s.out.turn();
    CHECK(calls == 0); // Segno works it out
    s.answer(segno_ok, {0.0, 0.5, 1.0});
    CHECK((values == std::vector<float>{0, 0.5f, 1}));
    ask();
    s.answer(segno_gone);
    CHECK(none == 1 && calls == 2);
}

TEST(window_colors_from_segno, "window colours come from Segno or say gone when absent (Contract 6.9)") {
    stage s;
    std::optional<window_colors> got;
    int none = 0, calls = 0;
    const auto ask = [&](std::string id) {
        s.segno->window_colors(std::move(id), s.alive, [&](answer<window_colors> a) {
            ++calls;
            none += a.gone;
            got = a.value;
        });
    };
    ask("cv_1");
    CHECK((s.bridge.last().what == json{{"ask", "windowColors"}, {"coverId", "cv_1"}}));
    s.answer(segno_ok, {{"scheme", "light"}, {"ground", "#f3e600"}, {"ink", "#191800"}, {"accent", "#d51675"}});
    CHECK(got && got->light && got->ground == (rgb{0xf3, 0xe6, 0x00}) && got->ink == (rgb{0x19, 0x18, 0x00}) && got->accent == (rgb{0xd5, 0x16, 0x75}));
    ask("cv_2");
    s.answer(segno_gone);
    CHECK(!got && none == 1 && calls == 2);
    ask("");
    s.out.turn();
    CHECK(!got && none == 2 && calls == 3);
}

TEST(versions_that_do_not_fit, "an app and a Segno that do not fit together say which one is too old (REQ-SES-09)") {
    stage s;
    s.update({{"type", "versions"}, {"versions", "fit"}});
    CHECK(!s.heard(change::notice));
    s.update({{"type", "versions"}, {"versions", "serverTooOld"}});
    s.update({{"type", "connection"}, {"state", "wrongVersion"}});
    CHECK(s.segno->notice() == L"Your Segno server is too old for this app. Update Segno on your server.");
    CHECK(s.segno->connection() == connection::server_error);
    s.segno->sign_out();
    s.answer(segno_ok, {{"revoked", true}});
    std::vector<sign_in_fault> faults;
    for (const auto status : {segno_app_too_old, segno_server_too_old}) {
        s.segno->sign_in(L"a", L"b", L"c", s.alive, [&](sign_in_fault f) { faults.push_back(f); });
        s.answer(status);
    }
    CHECK((faults == std::vector{sign_in_fault::app_too_old, sign_in_fault::server_too_old}));
}
TEST(questions_and_their_answers, "an answer comes on a later turn, to whoever still lives, as gone or as failed") {
    stage s;
    int came = 0, gone = 0;
    s.segno->album("al", s.alive, [&](answer<album_page> a) { a.gone ? ++gone : ++came; });
    CHECK((s.bridge.last().what == json{{"ask", "album"}, {"id", "al"}}));
    s.bridge.answer(s.bridge.last().number, segno_gone);
    CHECK(gone == 0);
    s.out.turn();
    CHECK(gone == 1);
    s.segno->album("al", s.alive, [&](answer<album_page> a) { came += a.value ? 100 : 1; });
    s.answer(segno_ok, {{"album", 5}}); // not as described
    CHECK(came == 1 && s.out.problems.size() == 1);
    s.segno->album("al", s.alive, [&](answer<album_page>) { ++came; });
    s.alive.reset();
    s.answer(segno_no_answer);
    CHECK(came == 1);
}

TEST(long_lists, "a long list comes in two steps, then from memory, and once more only when it has changed") {
    stage s;
    const auto album = [](const char* name) { return json{{"id", name}, {"name", name}}; };
    const auto list = [&](std::vector<json> albums) { return json{{"albums", albums}, {"headings", json::array()}}; };
    std::vector<size_t> came;
    size_t beginnings = 0;
    const auto ask = [&] {
        came.clear(), beginnings = 0;
        s.bridge.requests.clear();
        s.segno->albums(album_order::title, s.alive, [&](answer<album_list> a) { came.push_back(a.value ? a.value->albums.size() : 99), beginnings += a.beginning; });
    };
    ask();
    CHECK(s.bridge.requests.size() == 2 && s.bridge.requests[0].what["ask"] == "albumsStart");
    CHECK(s.bridge.requests[1].what["order"] == "title");
    s.bridge.answer(s.bridge.requests[0].number, segno_ok, list({album("a")}));
    s.bridge.answer(s.bridge.requests[1].number, segno_ok, list({album("a"), album("b")}));
    s.out.turn();
    CHECK((came == std::vector<size_t>{1, 2}) && beginnings == 1);
    ask();
    CHECK(s.bridge.requests.size() == 1 && came.empty());
    s.out.turn();
    CHECK(came == std::vector<size_t>{2} && beginnings == 0);
    s.answer(segno_ok, list({album("a"), album("b")}));
    CHECK(came.size() == 1);
    ask();
    s.out.turn();
    s.answer(segno_ok, list({album("b")}));
    CHECK((came == std::vector<size_t>{2, 1}));
    ask();
    s.out.turn();
    s.answer(segno_no_answer); // what is shown stays
    CHECK(came == std::vector<size_t>{1});
    // The whole first, then the beginning: that would be a step back.
    s.segno->sign_out();
    s.answer(segno_ok, {{"revoked", true}});
    s.segno->sign_in(L"a", L"b", L"c", s.alive, [](sign_in_fault) {});
    s.answer(segno_ok, signed_in);
    ask();
    s.bridge.answer(s.bridge.requests[1].number, segno_ok, list({album("a"), album("b")}));
    s.bridge.answer(s.bridge.requests[0].number, segno_ok, list({album("a")}));
    s.out.turn();
    CHECK(came == std::vector<size_t>{2});
    // A short list: the page still hears that this is all of it. And one that breaks off says so.
    s.segno->sign_out();
    s.answer(segno_ok, {{"revoked", true}});
    s.segno->sign_in(L"a", L"b", L"c", s.alive, [](sign_in_fault) {});
    s.answer(segno_ok, signed_in);
    ask();
    s.bridge.answer(s.bridge.requests[0].number, segno_ok, list({album("a")}));
    s.bridge.answer(s.bridge.requests[1].number, segno_no_answer, {});
    s.out.turn();
    CHECK((came == std::vector<size_t>{1, 99}) && beginnings == 1);
    ask();
    s.bridge.answer(s.bridge.requests[0].number, segno_ok, list({album("a")}));
    s.bridge.answer(s.bridge.requests[1].number, segno_ok, list({album("a")}));
    s.out.turn();
    CHECK((came == std::vector<size_t>{1, 1}) && beginnings == 1);
}

TEST(edits_name_their_songs, "edits say which songs were meant, and Segno Core looks up an album's") {
    stage s;
    s.update(live_json({"so_1", "so_2", "so_3"}, 0));
    s.segno->remove_rows({{2, "so_3"}, {0, "so_1"}, {2, "so_3"}}, s.alive, {});
    CHECK((s.bridge.presses.back() == json{{"press", "remove"}, {"indices", {0, 2}}, {"songIds", {"so_1", "so_3"}}}));
    s.segno->jump_to({1, "so_2"});
    CHECK((s.bridge.presses.back() == json{{"press", "jump"}, {"index", 1}, {"songId", "so_2"}}));
    s.segno->insert_at(service::album_id{"al"}, {1, "so_1", "so_2"}, s.alive, {});
    CHECK((s.bridge.presses.back() ==
           json{{"press", "insert"}, {"at", 1}, {"before", "so_1"}, {"after", "so_2"}, {"songs", {{"album", "al"}}}}));
    s.segno->append(service::playlist_id{"pl"});
    CHECK((s.bridge.presses.back() == json{{"press", "append"}, {"songs", {{"playlist", "pl"}}}}));
    s.segno->play_next(service::song_ids{{"so_8"}});
    CHECK((s.bridge.presses.back()["songs"] == json{{"ids", {"so_8"}}}));
    s.segno->play(service::song_ids{{"so_8"}}, 0, 5);
    CHECK((s.bridge.presses.back() ==
           json{{"press", "load"}, {"what", {{"songs", {{"ids", {"so_8"}}}}}}, {"index", 0}, {"ms", 5}}));
    s.update({{"type", "notice"}, {"notice", "notAdded"}, {"about", nullptr}, {"reason", "empty"}});
    CHECK(s.segno->notice() == L"There are no songs in it");
}

TEST(edits_say_what_became_of_them,
     "an edit names the rows that the user saw, and tells once whether it is done (REQ-QUE-03, REQ-CON-14)") {
    stage s;
    s.update(live_json({"so_1", "so_2", "so_3"}, 0));
    std::vector<outcome> told;
    const auto then = [&](outcome o) { told.push_back(o); };
    const auto pressed = [&](const char* what, size_t number) {
        s.update({{"type", "pressed"}, {"press", number}, {"outcome", what}});
        return told.empty() ? outcome::refused : told.back();
    };
    s.segno->remove_rows({{2, "so_3"}, {1, "so_seen"}}, s.alive, then);
    CHECK((s.bridge.presses.back() == json{{"press", "remove"}, {"indices", {1, 2}}, {"songIds", {"so_seen", "so_3"}}}));
    s.segno->move_rows({{2, "so_3"}}, 1, s.alive, then);
    CHECK((s.bridge.presses.back() == json{{"press", "move"}, {"indices", {2}}, {"songIds", {"so_3"}}, {"to", 1}}));
    CHECK(pressed("done", 2) == outcome::done && told.size() == 1);
    s.update({{"type", "notice"}, {"notice", "queueChanged"}, {"about", nullptr}, {"reason", nullptr}});
    CHECK(pressed("failed", 1) == outcome::changed && told.size() == 2);
    CHECK(s.segno->notice() == L"The queue changed meanwhile, so nothing was done");
    s.segno->insert_at(service::artist_id{"ar"}, {3, "so_3", ""}, s.alive, then);
    const json artist{{"artist", {{"id", "ar"}, {"order", "discography"}, {"shuffle", false}}}};
    CHECK((s.bridge.presses.back() == json{{"press", "insert"}, {"songs", artist}, {"at", 3}, {"before", "so_3"}, {"after", nullptr}}));
    s.update({{"type", "notice"}, {"notice", "notAdded"}, {"about", nullptr}, {"reason", "noAnswer"}});
    CHECK(pressed("failed", 3) == outcome::no_answer);
    s.segno->skip_album(s.alive, then);
    CHECK((s.bridge.presses.back() == json{{"press", "skipAlbum"}}) && pressed("givenUp", 4) == outcome::refused && told.size() == 4);
    s.segno->remove_rows({}, s.alive, then);
    CHECK(told.size() == 4); // on a later turn
    s.out.turn();
    CHECK(told.size() == 5 && s.bridge.presses.size() == 4);
    auto gone = std::make_shared<int>();
    s.segno->skip_album(gone, then);
    gone.reset();
    pressed("done", 5);
    CHECK(told.size() == 5);
    const auto presses = s.bridge.presses.size();
    s.segno->give_up_edit();
    CHECK(s.bridge.presses.size() == presses && s.segno->notice() == words::notice("queueChanged", {}, {}));
    s.segno->jump_to({1, "so_seen"});
    CHECK((s.bridge.presses.back() == json{{"press", "jump"}, {"index", 1}, {"songId", "so_seen"}}));
}

TEST(nobody_waits_for_ever, "what cannot be known any more is told as refused, at a sign-out and at the end (REQ-CON-14, FB-Q-03)") {
    for (const bool signs_out : {true, false}) {
        stage s;
        std::vector<outcome> told;
        const auto then = [&](outcome o) { told.push_back(o); };
        s.segno->skip_album(s.alive, then);
        s.segno->save_queue(L"Mix", "qu", s.alive, then);
        s.segno->delete_playlist("pl", 1, s.alive, then);
        if (signs_out) s.segno->sign_out();
        else s.segno->quit(0);
        CHECK(told.empty() == signs_out);
        s.out.turn();
        CHECK((told == std::vector(3, outcome::refused)) && s.segno->notice().empty());
        for (const auto& r : std::vector(s.bridge.requests)) s.bridge.answer(r.number, segno_cancelled);
        s.out.turn();
        s.segno->skip_album(s.alive, then); // nobody is signed in
        CHECK(told.size() == 3);
    }
}

TEST(the_whole_queue, "commands for an artist, a new queue, an earlier one and a DJ (REQ-QUE-05, REQ-QUE-07)") {
    stage s;
    const auto pressed = [&] { return s.bridge.presses.back(); };
    const auto artist = [](const char* order, bool shuffle) {
        return json{{"artist", {{"id", "ar"}, {"order", order}, {"shuffle", shuffle}}}};
    };
    s.segno->play_artist("ar", service::artist_order::newest, false);
    CHECK((pressed() == json{{"press", "load"}, {"what", artist("newest", false)}, {"index", 0}}));
    s.segno->play_artist("ar", service::artist_order::best, true);
    CHECK((pressed()["what"] == artist("best", true)));
    s.segno->play_artist_next("ar");
    CHECK((pressed() == json{{"press", "playNext"}, {"songs", artist("discography", false)}}));
    s.segno->append_artist("ar");
    CHECK((pressed() == json{{"press", "append"}, {"songs", artist("discography", false)}}));
    s.segno->new_queue();
    CHECK((pressed() == json{{"press", "new"}}));
    s.segno->go_on_with("q_2");
    CHECK((pressed() == json{{"press", "switch"}, {"queueId", "q_2"}}));
    s.segno->play_dj("st");
    CHECK((pressed() == json{{"press", "load"}, {"what", {{"station", "st"}}}, {"index", 0}}));

    const json album{{"title", "First"}, {"cover", {{"id", "co"}}}, {"songCount", 3}};
    const auto queue = [&](const char* id, json by) {
        return json{{"id", id}, {"title", "First"}, {"playedAt", nullptr}, {"playedBy", by}, {"finished", false}, {"albums", {album}},
                    {"resume", 0}, {"done", 1}, {"shownFrom", 0}, {"shownTo", 1}};
    };
    const auto by = [](const char* id) { return json{{"deviceId", id}, {"deviceName", id}, {"kind", "laptop"}}; };
    s.update({{"type", "queues"}, {"queues", {queue("q_1", by("de_here")), queue("q_2", by("de_other")), queue("q_3", nullptr)}}});
    const auto& all = s.segno->earlier_queues();
    CHECK(s.heard(change::queues) && all.size() == 3 && all[0].device.empty() && all[0].played_by == device_kind::laptop);
    CHECK(all[1].device == L"de_other" && !all[2].played_by && all[2].albums[0].song_count == 3);
    s.segno->sign_out();
    CHECK(all.empty());
}

TEST(playlists_are_saved_and_deleted,
     "a saved queue says what became of it, and a deletion is for the version that was seen (REQ-BRW-12)") {
    stage s;
    std::vector<outcome> told;
    const auto then = [&](outcome o) { told.push_back(o); };
    s.segno->save_queue(L"Mix", "qu", s.alive, then);
    CHECK((s.bridge.last().what == json{{"ask", "saveQueue"}, {"name", "Mix"}, {"queueId", "qu"}}));
    s.answer(segno_ok, {{"id", "pl"}});
    s.segno->save_queue(L"Mix", "qu", s.alive, then);
    s.answer(segno_no_answer);
    CHECK((told == std::vector{outcome::done, outcome::no_answer}) && !s.heard(change::notice)); // the page says it
    const auto deletes = [&](int32_t status, const json& j) {
        s.changes.clear();
        s.segno->delete_playlist("pl", 3, s.alive, then);
        CHECK((s.bridge.last().what == json{{"ask", "deletePlaylist"}, {"id", "pl"}, {"version", 3}}));
        s.answer(status, j);
        CHECK(s.heard(change::library));
        return told.back();
    };
    CHECK(deletes(segno_ok, {{"deleted", true}}) == outcome::done && !s.heard(change::notice));
    CHECK(deletes(segno_ok, {{"deleted", false}}) == outcome::changed && s.segno->notice() == words::playlist_changed);
    CHECK(deletes(segno_no_answer, {}) == outcome::no_answer && s.segno->notice() == words::playlist_not_deleted);
    CHECK(deletes(segno_ok, 5) == outcome::refused && s.out.problems.size() == 1);
}

TEST(a_dj_plays, "the DJ has a name, and a dislike can be taken back (REQ-QUE-07)") {
    stage s;
    json live = live_json({"so_1"}, 0);
    live["queue"]["station"] = "st";
    s.update(live);
    const auto& dj = s.segno->live().dj;
    CHECK(dj && dj->id == "st" && dj->name.empty() && (s.bridge.last().what == json{{"ask", "stations"}}));
    s.update(live);
    CHECK(s.bridge.requests.size() == 1); // asked once
    s.answer(segno_no_answer);
    s.update(live);
    CHECK(s.bridge.requests.size() == 2);
    s.changes.clear();
    const json all{{{"id", "st"}, {"name", "Radio"}, {"summary", "All of it"}, {"icon", "bolt"}, {"albumCount", 4}},
                   {{"id", "none"}, {"name", "New"}, {"summary", "What is new"}, {"icon", "new"}, {"albumCount", 0}}};
    s.answer(segno_ok, all);
    CHECK(dj->name == L"Radio" && s.heard(change::live));
    std::vector<segno::dj> djs;
    s.segno->djs(s.alive, [&](answer<std::vector<segno::dj>> a) { djs = *a.value; });
    s.answer(segno_ok, all);
    CHECK(djs.size() == 2 && djs[0].about == L"All of it" && djs[0].sign == dj::sign::bolt);
    CHECK(djs[1].about == L"Nothing to play yet" && djs[1].sign == dj::sign::waves);

    std::vector<outcome> told;
    s.segno->dislike_album("al", s.alive, [&](outcome o) { told.push_back(o); });
    CHECK((s.bridge.presses.back() == json{{"press", "dislike"}, {"albumId", "al"}}));
    s.update({{"type", "notice"}, {"notice", "disliked"}, {"about", "al"}, {"reason", nullptr}});
    s.update({{"type", "pressed"}, {"press", 1}, {"outcome", "done"}});
    CHECK(told == std::vector{outcome::done} && s.segno->notice() == L"“First” will not play on Radio again");
    const auto undo = s.segno->notice_undo();
    CHECK(undo && undo->dj_id == "st" && undo->album_id == "al");
    s.segno->undo(*undo);
    CHECK((s.bridge.last().what == json{{"ask", "undoDislike"}, {"stationId", "st"}, {"albumId", "al"}}));
    s.answer(segno_ok, json::object());
    CHECK(s.segno->notice() == L"“First” may play on Radio again" && !s.segno->notice_undo());
    s.segno->undo(*undo);
    s.answer(segno_no_answer);
    CHECK(s.segno->notice() == words::no_answer);
}

TEST(where_the_music_plays,
     "Play On has what each device is, this computer among them, and the one that Segno lost (REQ-CON-08, REQ-CON-09)") {
    stage s;
    json live = live_json({"so_1"}, 0, nullptr, "de_phone");
    live["playOn"] = {{{"deviceId", "de_here"}, {"deviceName", "Study"}, {"kind", "desktop"}},
                      {{"deviceId", "de_phone"}, {"deviceName", "Kitchen"}, {"kind", "phone"}, {"isHolder", true}}};
    live["movingTo"] = "de_here";
    s.update(live);
    const auto& l = s.segno->live();
    CHECK(l.devices.size() == 2 && l.devices[0].here && l.devices[0].kind == device_kind::desktop);
    CHECK(!l.devices[1].here && l.devices[1].plays);
    CHECK(l.elsewhere == L"Kitchen" && l.elsewhere_kind == device_kind::phone && l.moving_to == "de_here" && !l.lost);
    live["activePlayer"] = nullptr;
    live["lost"] = {{"deviceId", "de_phone"}, {"deviceName", "Kitchen"}, {"kind", "phone"}};
    s.update(live);
    CHECK(l.lost && l.lost->name == L"Kitchen" && l.lost->kind == device_kind::phone && l.elsewhere.empty());
}

TEST(more_of_a_search, "a search says how many there are, and more of one kind is asked for (REQ-BRW-06)") {
    stage s;
    std::optional<search_results> found;
    const auto then = [&](answer<search_results> a) { found = std::move(a.value); };
    s.segno->search_more(L"one", result_kind::songs, 20, 100, s.alive, then);
    CHECK((s.bridge.last().what == json{{"ask", "searchMore"}, {"text", "one"}, {"kind", "songs"}, {"offset", 20}, {"count", 100}}));
    s.answer(segno_ok, {{"artists", json::array()}, {"albums", json::array()}, {"songs", {song_json("so_1", "One")}},
                        {"total", {{"artists", 0}, {"albums", 0}, {"songs", 40}}}, {"best", nullptr}});
    CHECK(found && found->songs.size() == 1 && found->songs_total == 40 && !found->best);
    s.segno->read_playlist("pl", s.alive, [](answer<playlist_page>) {});
    CHECK((s.bridge.last().what == json{{"ask", "playlist"}, {"id", "pl"}}));
}

TEST(the_artists_played_last, "the artists of the albums played last, in Segno's order (REQ-BRW)") {
    stage s;
    std::vector<artist> found;
    s.segno->recent_artists(24, s.alive, [&](answer<std::vector<artist>> a) { found = *a.value; });
    CHECK((s.bridge.last().what == json{{"ask", "recentArtists"}, {"count", 24}}));
    s.answer(segno_ok, {{{"id", "ar_2"}, {"name", "Zoe"}, {"letter", "Z"}, {"albumCount", 2}}, {{"id", "ar_1"}, {"name", "Ann"}, {"letter", "A"}, {"albumCount", 1}}});
    CHECK(found.size() == 2 && found[0].id == "ar_2" && found[1].name == L"Ann");
}

TEST(why_a_song_starts, "a file of the user's own gives way to what is pressed here and to Play On (FB-PLY-04)") {
    stage s;
    int starts = 0;
    for (const char* why : {"asked", "goesOn", "pressed", "playOn"}) {
        s.segno->player().plays(0);
        s.bridge.events.clear();
        s.bridge.command(load_json(++starts, why));
        s.out.turn();
        const bool refused = starts <= 2;
        CHECK((s.bridge.events.front() == segno_busy) == refused && s.player.starts == (refused ? 0 : starts - 2));
    }
}
TEST(nothing_after_the_end, "after quit() nothing is called and nothing may sound (FB-Q-03)") {
    stage s;
    int came = 0;
    s.segno->album("al", s.alive, [&](answer<album_page>) { ++came; });
    s.bridge.command(load_json(1));
    s.out.turn();
    CHECK(s.segno->songs().allowed(1));
    s.bridge.answer(s.bridge.last().number, segno_ok, {{"album", {{"id", "al"}}}, {"songs", json::array()}});
    CHECK(s.segno->quit(1900) && s.bridge.closed && !s.segno->songs().allowed(1));
    s.out.turn();
    CHECK(came == 0);
}

TEST(without_a_bridge, "without the DLL the pages work, signed out") {
    fake_host out;
    quiet player;
    const fs::path folder = fs::temp_directory_path() / "segno-test-none";
    bridge_service segno(out, player, std::nullopt, {"1.0", "Study", "", false, folder});
    const auto alive = std::make_shared<int>();
    auto fault = sign_in_fault::none;
    bool answered = false;
    segno.sign_in(L"a", L"b", L"c", alive, [&](sign_in_fault f) { fault = f; });
    segno.albums(album_order::added, alive, [&](answer<album_list> a) { answered = !a.value && !a.gone; });
    segno.press(service::button::play);
    out.turn();
    CHECK(fault == sign_in_fault::other && answered && segno.connection() == connection::signed_out && !fs::exists(folder));
    CHECK(!load_bridge(L"C:\\no-such-folder\\segno_bridge.dll"));
}

TEST(a_cover_becomes_a_square, "a cover is the middle of its picture, scaled and premultiplied") {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const auto wide = decode_cover(bitmap_file(4, 2, {green, red, red, green, green, red, red, green}), 2);
    CHECK(wide && *wide == std::vector<uint32_t>(4, red));
    const auto large = decode_cover(bitmap_file(1, 1, {green}), 3);
    CHECK(large && *large == std::vector<uint32_t>(9, green));
    CHECK(!decode_cover(std::vector<uint8_t>{1, 2, 3}, 2));
    if (SUCCEEDED(com)) CoUninitialize();
}

TEST(covers_come_newest_first, "eight covers at once, the newest question first, and none for a page that is gone") {
    stage s;
    int came = 0;
    s.bridge.requests.clear();
    auto gone = std::make_shared<int>();
    const auto comes = [&](answer<std::vector<uint32_t>> a) { came += a.value ? 1 : 0; };
    for (int i = 0; i < 10; ++i) s.segno->cover({"co_" + std::to_string(i)}, 2, i == 9 ? gone : s.alive, comes);
    gone.reset();
    s.out.turn();
    CHECK(s.bridge.requests.size() == 8);
    const json newest{{"id", "co_8"}, {"generated", false}};
    CHECK((s.bridge.requests[0].what == json{{"ask", "cover"}, {"cover", newest}, {"pixels", 2}, {"again", false}}));
    const auto first = s.bridge.requests[0].number;
    s.bridge.answer(first, segno_ok, {}, bitmap_file(1, 1, {red}));
    CHECK(s.out.until([&] { return came == 1; }) && s.bridge.requests.size() == 9 && s.bridge.last().what["cover"]["id"] == "co_0");
}

TEST(a_damaged_cover_is_asked_for_again, "a damaged cover is asked for once more, then it is none (REQ-COV)") {
    stage s;
    std::vector<bool> came;
    s.bridge.requests.clear();
    const auto ask = [&] {
        s.segno->cover({"co"}, 2, s.alive, [&](answer<std::vector<uint32_t>> a) { came.push_back(a.value.has_value()); });
        s.out.turn();
    };
    const std::vector<uint8_t> damaged{1, 2, 3};
    ask();
    s.bridge.answer(s.bridge.last().number, segno_ok, {}, damaged);
    CHECK(s.out.until([&] { return s.bridge.requests.size() == 2; }) && s.bridge.last().what["again"] == true && came.empty());
    s.bridge.answer(s.bridge.last().number, segno_ok, {}, bitmap_file(1, 1, {red}));
    CHECK(s.out.until([&] { return came.size() == 1; }) && came[0]);
    ask();
    s.bridge.answer(s.bridge.last().number, segno_ok, {}, damaged);
    CHECK(s.out.until([&] { return s.bridge.requests.size() == 4; }));
    s.bridge.answer(s.bridge.last().number, segno_ok, {}, damaged);
    CHECK(s.out.until([&] { return came.size() == 2; }) && !came[1] && s.bridge.requests.size() == 4);
}

TEST(an_artists_page, "REQ-BRW-05: an artist's facts, and the part of the page for each album; a word that is not known yet makes it an album") {
    const auto albums = json::array({{{"id", "a"}}, {{"id", "b"}}, {{"id", "c"}}, {{"id", "d"}}});
    const json artist{{"id", "ar"}, {"name", "Ann"}, {"albumCount", 3}, {"genres", {"Folk", "Dub"}}, {"songCount", 41}, {"playCount", 212},
                      {"lastPlayedAt", "2026-12-22T04:00:01.123Z"}, {"meanRating", 4.1}};
    const auto page = read_artist(json{{"artist", artist}, {"albums", albums}, {"sections", {"eps", "appearsOn", "something later"}}}.dump());
    CHECK(page.artist.genres == std::vector<std::wstring>({L"Folk", L"Dub"}) && page.artist.song_count == 41 && page.artist.play_count == 212);
    CHECK(page.artist.last_played == 1797912001000 && page.artist.mean_rating == 4.1);
    CHECK(page.sections == std::vector({release::eps, release::appears_on, release::albums, release::albums}));
}

TEST(the_bridges_json, "all that a page shows of an album, and headings in the words of the design guide (§8)") {
    const json one{{"id", "al"},
                   {"name", "First"},
                   {"artistName", "Ann, Ben"},
                   {"credit", {{{"text", "Ann, "}, {"artistId", "ar"}}, {{"text", "Ben"}, {"artistId", nullptr}}}},
                   {"originalReleaseDate", {{"year", 1999}, {"month", 5}, {"day", nullptr}}},
                   {"edition", {{"title", "Remaster"}, {"year", nullptr}}},
                   {"userRating", 4},
                   {"createdAt", "2026-12-22T04:00:01.123Z"},
                   {"lastListenedAt", nullptr},
                   {"songCount", 4},
                   {"progress", "unfinished"},
                   {"resume",
                    {{"songId", "so"}, {"index", 1}, {"positionMs", 30000}, {"songDurationMs", 60000},
                     {"updatedBy", {{"deviceName", "Kitchen"}}}}}};
    const auto list = read_albums(json{{"albums", {one}},
                                       {"headings",
                                        {{{"start", 0}, {"kind", "thisWeek"}},
                                         {{"start", 1}, {"kind", "earlierInMonth"}, {"month", 12}},
                                         {{"start", 2}, {"kind", "year"}, {"year", nullptr}},
                                         {{"start", 3}, {"kind", "letter"}, {"letter", "B"}}}}}
                                      .dump());
    const auto& a = list.albums.at(0);
    CHECK(a.by.size() == 2 && a.by[0].artist_id == "ar" && a.by[1].artist_id.empty() && a.original_year == 1999);
    CHECK(a.edition == L"Remaster" && a.rating == 4 && a.created == 1797912001000 && a.last_heard == 0);
    CHECK(near_to(a.heard, 0.375f) && a.resume->device == L"Kitchen" && !a.resume->by && a.resume->when == 0 && a.progress == progress::unfinished);
    std::vector<std::wstring> headings;
    for (const auto& h : list.headings) headings.push_back(h.text);
    CHECK((headings == std::vector<std::wstring>{L"This Week", L"Earlier in December", L"Undated", L"B"}));
    CHECK(std::holds_alternative<nothing_new>(read_update(R"({"type":"something later"})")));
    const auto load = read_command(R"({"do":"load","current":{"start":4294967297,"songId":null,"suffix":null,"gainDb":-7.5},)"
                                   R"("next":null,"ms":5,"fadesIn":true})");
    CHECK(load.what == player_command::does::load && load.current->start == 4294967297 && load.current->gain_db == -7.5);
    CHECK(!load.next && load.ms == 5 && load.fades_in && !load.wanted_here && load.current->suffix.empty());
}
