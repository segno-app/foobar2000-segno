#include "segno/player.h"
#include "segno/queue_order.h"
#include "test.h"

#include <string>
#include <thread>

using namespace segno;
using namespace std::chrono_literals;

// The player between a core and a foobar2000 that only write down what they are told, on a clock of the test.
namespace {

struct outside : sound {
    std::vector<std::string> said;
    int64_t at = 0;
    void start(uint64_t s, int64_t ms) override {
        at = ms;
        say("start", s, ms);
    }
    void follow(uint64_t s) override { say("follow", s); }
    void hold() override { said.push_back("hold"); }
    void seek(int64_t ms) override { say("seek", ms); }
    void pause() override { said.push_back("pause"); }
    void resume(int64_t ms) override { say("resume", ms); }
    void stop() override { said.push_back("stop"); }
    int64_t place() const override { return at; }
    template <class... N>
    void say(std::string what, N... n) {
        ((what += " " + std::to_string(n)), ...);
        said.push_back(what);
    }
};

struct stage {
    starts all;
    outside out;
    bool can_go_next = true;
    std::vector<std::string> told, pressed;
    player play{all, out,
                {
                    .tell =
                        [this](segno_player_event_kind k, uint64_t s, uint64_t v) {
                            static constexpr const char* names[] = {"sounding", "place",      "waiting", "next",     "advanced",
                                                                    "ended",    "unplayable", "broken",  "no output", "busy"};
                            told.push_back(std::string(names[k]) + " " + std::to_string(s) + " " + std::to_string(v));
                        },
                    .press =
                        [this](player::press p, int64_t ms) {
                            static constexpr const char* names[] = {"play", "play here", "pause", "pause here", "next", "previous", "seek"};
                            pressed.push_back(names[static_cast<int>(p)] + (ms ? " " + std::to_string(ms) : std::string()));
                        },
                    .can_go_next = [this] { return can_go_next; },
                }};
    player::clock::time_point now{1h};

    using list = std::vector<std::string>;
    static cue song(uint64_t start) { return {start, "so_" + std::to_string(start % 100), "flac", -3}; }
    void load(uint64_t start, uint64_t next = 0, int64_t ms = 0, bool wanted_here = false) {
        play.command({player_command::does::load, song(start), next ? std::optional(song(next)) : std::nullopt, ms, ms > 0, wanted_here}, now);
    }
    void command(player_command::does what, int64_t ms = 0) { play.command({what, {}, {}, ms}, now); }
    // foobar2000 plays it, and it is heard
    void sounds(uint64_t start, uint64_t next = 0) {
        load(start, next);
        play.plays(start);
        wait(100ms, 100);
        clear();
    }
    void wait(std::chrono::milliseconds by, int64_t moves) {
        now += by;
        out.at += moves;
        play.look(now);
    }
    void clear() {
        out.said.clear();
        told.clear();
        pressed.clear();
    }
};

} // namespace

TEST(player_tells_when_a_song_can_be_heard_and_where_it_is, "a start is told when its place moves, then once a second (REQ-PLY-04)") {
    stage s;
    s.load(1, 2);
    CHECK((s.out.said == stage::list{"start 1 0", "follow 2"}));
    CHECK((s.told == stage::list{"next 2 0"}));
    s.play.plays(1);
    s.wait(100ms, 0);
    CHECK(s.told.size() == 1);
    s.wait(100ms, 50);
    CHECK((s.told == stage::list{"next 2 0", "sounding 1 0", "place 1 50"}));
    s.clear();
    for (int i = 0; i < 25; ++i) s.wait(100ms, 100);
    CHECK((s.told == stage::list{"place 1 1050", "place 1 2050"}));
}

TEST(player_goes_on_without_a_gap, "the next song is told as advanced and heard on its own (REQ-SND-02)") {
    stage s;
    s.sounds(1, 2);
    CHECK(s.all.allowed(1) && s.all.allowed(2));
    s.play.plays(2);
    CHECK((s.told == stage::list{"advanced 1 2"}));
    CHECK(s.out.said.empty() && s.all.allowed(2) && !s.all.allowed(1));
    s.out.at = 0;
    s.wait(100ms, 40);
    CHECK((s.told == stage::list{"advanced 1 2", "sounding 2 0", "place 2 40"}));
    s.play.command({player_command::does::next, {}, stage::song(3)}, s.now);
    CHECK((s.out.said == stage::list{"follow 3"}) && s.told.back() == "next 3 0" && s.all.allowed(3));
}

TEST(player_ends, "the end of the last song, and foobar2000's Stop After Current") {
    stage s;
    s.sounds(1);
    s.all.finished(1, true);
    s.play.stopped(player::stop_by::end);
    CHECK((s.told == stage::list{"ended 1 0"}) && s.pressed.empty() && !s.all.allowed(1));
    s.sounds(2, 3);
    s.all.finished(2, true);
    s.play.stopped(player::stop_by::after_current);
    CHECK(s.told.empty() && (s.pressed == stage::list{"pause"}));
    s.sounds(4);
    s.play.stopped(player::stop_by::other); // foobar2000 closes: Segno gets the place from the core's own end
    CHECK(s.told.empty() && s.pressed.empty() && !s.play.plays_segno());
}

TEST(player_says_why_a_song_failed, "broken bytes, a damaged file and one that never gives sound are three things (REQ-SND-07)") {
    stage s;
    s.sounds(1, 2);
    s.all.ended_badly(1, starts::fate::broke);
    s.all.ended_badly(1, starts::fate::damaged); // the decoder's opinion on bytes that did not come
    s.play.plays(2);                             // foobar2000 goes on by itself
    CHECK((s.told == stage::list{"broken 1 100"}) && (s.out.said == stage::list{"stop"}) && !s.all.allowed(2));
    s.sounds(3);
    s.all.ended_badly(3, starts::fate::damaged);
    s.play.stopped(player::stop_by::end);
    CHECK((s.told == stage::list{"unplayable 3 100"}));
    s.clear();
    s.out.at = 0;
    s.load(4);
    s.play.stopped(player::stop_by::end);
    CHECK(s.told.back() == "unplayable 4 0");
    // One so short that no place was seen was heard all the same.
    s.load(5);
    s.all.gave_sound(5);
    s.all.finished(5, true);
    s.play.stopped(player::stop_by::end);
    CHECK(s.told.back() == "ended 5 0" && s.told[s.told.size() - 2] == "sounding 5 0");
}

TEST(player_has_no_output, "an output that cannot be opened or goes away pauses the live queue at its place, though foobar2000 calls it the end (FB-PLY-01)") {
    stage s;
    s.load(1);
    s.play.plays(1);
    s.clear();
    s.all.gave_sound(1); // foobar2000 opens its output for the first samples
    s.play.stopped(player::stop_by::end);
    CHECK((s.told == stage::list{"no output 1 0"}) && s.pressed.empty() && !s.play.plays_segno());
    s.sounds(2, 3);
    s.play.stopped(player::stop_by::after_current); // the next one waits, so it looks like that
    CHECK((s.told == stage::list{"no output 2 100"}) && s.pressed.empty() && !s.all.allowed(3));
}

TEST(player_is_silent_after_stop, "a stop ends a start that has not sounded yet, and what foobar2000 opens late may not sound") {
    stage s;
    s.load(1, 2);
    s.command(player_command::does::stop);
    CHECK(s.out.said.back() == "stop" && !s.all.allowed(1) && !s.all.allowed(2) && !s.play.plays_segno());
    s.clear();
    s.play.plays(1);
    s.wait(5s, 500);
    CHECK(s.told.empty());
}

TEST(player_pauses_and_resumes_the_open_song, "a pause keeps the song open but silent, and the same song goes on in it (REQ-SND-10)") {
    stage s;
    s.sounds(1, 2);
    s.play.paused(true); // foobar2000's Pause (FB-PLY-02)
    CHECK((s.pressed == stage::list{"pause"}) && s.out.said.empty());
    s.command(player_command::does::fade_out);
    CHECK((s.out.said == stage::list{"pause"}) && !s.all.allowed(1) && !s.play.plays_segno());
    s.clear();
    s.play.paused(false); // its Play: silent until Segno agrees
    CHECK((s.pressed == stage::list{"play"}) && (s.out.said == stage::list{"pause"}) && !s.all.allowed(1));
    s.clear();
    s.load(101, 2, 5000); // the same song under a new number
    CHECK((s.out.said == stage::list{"resume 5000", "follow 2"}) && s.all.allowed(1) && s.all.fades_in(1));
    s.out.at = 5000;
    s.wait(100ms, 100);
    CHECK((s.told == stage::list{"next 2 0", "sounding 101 0", "place 101 5100"}));
    // Another song is a new start.
    s.command(player_command::does::fade_out);
    s.clear();
    s.load(3, 0, 5000);
    CHECK((s.out.said == stage::list{"start 3 5000", "follow 0"}));
    // Its Play, and before Segno's start comes the music goes to another device.
    s.sounds(4);
    s.command(player_command::does::fade_out);
    s.play.paused(false);
    s.command(player_command::does::stop);
    CHECK(s.out.said.back() == "stop" && !s.play.plays_segno());
}

TEST(player_takes_foobars_commands_to_segno, "Next, Previous, Stop and a seek in foobar2000 control the live queue (FB-PLY-02)") {
    stage s;
    s.sounds(1, 2);
    s.play.starting(player::start_by::next);
    CHECK((s.pressed == stage::list{"next"}) && (s.out.said == stage::list{"stop"}) && !s.all.allowed(2));
    s.play.refused(2); // foobar2000 had opened it by itself
    CHECK(s.pressed.size() == 1);
    s.sounds(2);
    s.can_go_next = false;
    s.play.starting(player::start_by::next); // the end of the queue: silence here must not look like music there
    CHECK((s.pressed == stage::list{"pause"}));
    s.sounds(3, 4);
    s.play.starting(player::start_by::previous);
    CHECK((s.pressed == stage::list{"previous"}));
    s.clear();
    s.command(player_command::does::seek, 0); // the core stays in the song
    CHECK((s.out.said == stage::list{"start 3 0", "follow 4"}) && s.all.allowed(3) && (s.told == stage::list{"place 3 0"}));
    s.sounds(5);
    s.play.sought(30'000);
    CHECK((s.pressed == stage::list{"seek 30000"}));
    s.command(player_command::does::seek, 30'000);
    CHECK(s.out.said.empty() && (s.told == stage::list{"place 5 30000"})); // foobar2000 is there already
    s.command(player_command::does::seek, 10'000);
    CHECK((s.out.said == stage::list{"seek 10000"}));
    s.clear();
    s.play.stopped(player::stop_by::user);
    CHECK((s.pressed == stage::list{"pause"}) && !s.all.allowed(5));
}

TEST(player_lets_an_own_file_play, "a file of the user's own plays, and the live queue pauses at its place (FB-PLY-03)") {
    stage s;
    s.sounds(1, 2);
    s.play.starting(player::start_by::user);
    CHECK(!s.all.allowed(1) && (s.pressed == stage::list{"pause here"})); // at once: the file may take long to open
    s.clear();
    s.play.plays(0);
    CHECK((s.pressed == stage::list{"pause here"})); // for what was pressed meanwhile
    s.clear();
    s.command(player_command::does::stop); // the core's answer
    s.command(player_command::does::fade_out);
    CHECK(s.out.said.empty()); // the file plays on
    s.play.stopped(player::stop_by::end);
    s.sounds(3);
    s.all.finished(3, true);
    s.play.plays(0); // from foobar2000's queue, after the last song
    CHECK((s.told == stage::list{"ended 3 0"}) && s.pressed.empty() && s.out.said.empty());
}

TEST(player_own_file_ends_by_itself, "no song of Segno's waits behind the user's own file or cuts it short (FB-PLY-03)") {
    stage s;
    s.sounds(1, 2);
    s.play.starting(player::start_by::user);
    s.play.plays(0);
    CHECK((s.out.said == stage::list{"follow 0"}));
    s.clear();
    s.play.refused(2);
    CHECK(s.out.said.empty() && s.pressed.empty());
    s.play.starting(player::start_by::user); // the user starts our playlist while the file plays
    s.play.refused(2);
    CHECK((s.pressed == stage::list{"pause here", "play here"}));
}

TEST(player_skips_a_next_song_that_does_not_open, "a next song that cannot be opened is told as unplayable at its turn (REQ-SND-07)") {
    stage s;
    s.sounds(1, 2);
    s.all.ended_badly(2, starts::fate::damaged);
    s.wait(100ms, 0);
    s.wait(100ms, 0);
    CHECK((s.out.said == stage::list{"hold"}) && s.told.empty()); // the first one plays to its end
    s.play.plays(2);                                              // foobar2000 says so all the same
    CHECK((s.told == stage::list{"advanced 1 2", "unplayable 2 0"}) && s.out.said.back() == "stop" && !s.play.plays_segno());
    s.sounds(3, 4);
    s.all.finished(3, true);
    s.all.ended_badly(4, starts::fate::broke);
    s.play.stopped(player::stop_by::after_current); // or it stops there
    CHECK((s.told == stage::list{"ended 3 0"}) && s.pressed.empty() && s.out.said.empty());
}

TEST(player_knows_the_open_song_after_many_pauses, "however often a song was paused, its open start is known (REQ-SND-07, REQ-SND-10)") {
    stage s;
    s.sounds(1, 2);
    for (uint64_t i = 1; i <= 20; ++i) {
        s.command(player_command::does::fade_out);
        s.load(1 + 100 * i, 2 + 100 * i, 5000);
    }
    CHECK(s.out.said.back() == "follow 2002" && s.all.find(1) && s.all.allowed(1));
    s.all.reads(1, true);
    CHECK(s.all.waits_for(1, starts::clock::now() + 1s) >= 1s);
    s.all.ended_badly(1, starts::fate::damaged);
    s.play.stopped(player::stop_by::end);
    CHECK(s.told.back() == "unplayable 2001 5000");
}

TEST(player_own_file_gives_way, "an own file gives way to a press here and a Play On, not to a Play elsewhere (FB-PLY-04)") {
    stage s;
    s.play.plays(0);
    s.load(1, 2);
    CHECK((s.told == stage::list{"busy 1 0"}) && s.out.said.empty() && !s.all.allowed(1) && !s.play.plays_segno());
    s.load(3, 0, 0, true);
    CHECK((s.out.said == stage::list{"start 3 0", "follow 0"}) && s.all.allowed(3));
    s.play.plays(3);
    s.play.stopped(player::stop_by::user);
    s.play.plays(0);
    s.play.stopped(player::stop_by::user);
    s.clear();
    s.load(4); // nothing is in its way
    CHECK((s.out.said == stage::list{"start 4 0", "follow 0"}));
}

TEST(player_waits_for_a_slow_own_file, "an own file that is still opening is as good as one that plays, until it fails (FB-PLY-03, FB-PLY-04)") {
    using enum player_command::does;
    stage s;
    s.play.starting(player::start_by::user);
    s.load(1);
    CHECK((s.told == stage::list{"busy 1 0"}) && s.out.said.empty());
    s.play.stopped(player::stop_by::other); // it does not open
    s.load(2);
    CHECK((s.out.said == stage::list{"start 2 0", "follow 0"}));
    for (const auto end : {stop, fade_out}) { // of the song before it, which is silent already
        s.sounds(3);
        s.play.starting(player::start_by::user);
        s.clear();
        s.command(end);
        CHECK(s.out.said.empty() && !s.all.allowed(3));
        s.play.stopped(player::stop_by::other);
        s.clear();
    }
    s.play.starting(player::start_by::user);
    s.load(4, 0, 0, true);
    CHECK((s.out.said == stage::list{"start 4 0", "follow 0"}));
    s.play.plays(4);
    s.command(stop);
    CHECK(s.out.said.back() == "stop");
}

TEST(player_takes_back_a_press_before_an_own_file, "a file that the user starts is not cut short by what was pressed before it (FB-PLY-03)") {
    stage s;
    s.play.starting(player::start_by::user);
    CHECK((s.pressed == stage::list{"pause here"})); // at once: the start may arrive while the file still opens
    s.play.plays(0);
    CHECK((s.pressed == stage::list{"pause here", "pause here"}));
    s.play.plays(0); // foobar2000 goes on with the next file by itself: what was pressed since then counts
    CHECK(s.pressed.size() == 2);
}
TEST(player_starts_only_what_the_user_wants, "our playlist started by hand plays here, foobar2000's own resume nothing (REQ-CON-04)") {
    stage s;
    s.play.starting(player::start_by::foobar2000);
    s.play.refused(7);
    CHECK(s.pressed.empty() && (s.out.said == stage::list{"stop"}));
    s.play.starting(player::start_by::user);
    s.play.refused(7);
    CHECK((s.pressed == stage::list{"pause here", "play here"}));
    s.sounds(8);
    s.command(player_command::does::fade_out);
    s.clear();
    s.play.refused(8); // paused, and foobar2000 changes to another output
    CHECK(s.out.said.empty() && s.pressed.empty());
}

TEST(player_drops_what_was_decoded_ahead, "a next song that is replaced after foobar2000 has decoded it is not heard") {
    stage s;
    s.sounds(1, 2);
    s.play.command({player_command::does::next, {}, stage::song(3)}, s.now);
    CHECK((s.out.said == stage::list{"follow 3"}));
    s.all.gave_sound(3);
    s.play.command({player_command::does::next}, s.now);
    CHECK((s.out.said == stage::list{"follow 3", "follow 0", "seek 100"}));
    s.clear();
    s.play.plays(3); // it passes by without a sample
    CHECK(s.told.empty() && s.out.said.empty());
    s.all.finished(1, true);
    s.play.stopped(player::stop_by::end);
    CHECK((s.told == stage::list{"ended 1 0"}));
}

TEST(player_does_not_repeat, "foobar2000's own Repeat does not repeat a song of Segno's") {
    stage s;
    s.load(1);
    s.all.finished(1, true); // a short song is decoded before it is heard
    s.play.plays(1);
    CHECK(s.out.said.back() == "follow 0" && s.told.back() == "next 0 0");
    s.wait(100ms, 100);
    s.clear();
    s.play.plays(1);
    CHECK((s.out.said == stage::list{"stop"}) && (s.told == stage::list{"ended 1 0"}) && !s.all.allowed(1));
}

TEST(the_users_queue_waits, "our next song comes first in foobar2000's queue, then the user's own in their order (FB-PLY-06)") {
    const auto ours = [](const std::string& item) { return item.starts_with("ours"); };
    using list = stage::list;
    CHECK((queue_order(list{"ours"}, list{"x", "y"}, ours) == list{"ours", "x", "y"}));
    CHECK((queue_order(list{"z", "ours", "w"}, list{"x"}, ours) == list{"ours", "x", "z", "w"}));
    CHECK((queue_order(list{"z"}, list{"x"}, ours) == list{"x", "z"}) && queue_order(list{}, list{}, ours).empty());
}

TEST(starts_wait_until_they_may_sound, "a decoder waits while its start may not sound, and an end of the playback ends the wait") {
    starts all;
    all.order(stage::song(1), false);
    CHECK(!all.wait(1, [] { return true; }));
    std::thread allows([&] {
        std::this_thread::sleep_for(20ms);
        all.allow(1, 0);
    });
    CHECK(all.wait(1, [] { return false; }));
    allows.join();
    CHECK(!all.wait(9, [] { return false; })); // another one is wanted
}

TEST(song_types, "a file's type comes from Segno's suffix, else from its first bytes") {
    const auto type = [](std::string bytes, starts::facts f = {}) {
        return file_type(f, std::as_bytes(std::span(bytes.data(), bytes.size())));
    };
    using namespace std::string_literals;
    CHECK(type("OggS", {.suffix = "flac"}) == "flac");
    CHECK(type("fLaC\0\0"s) == "flac");
    CHECK(type("OggS\0\2"s + std::string(22, ' ') + "OpusHead") == "opus");
    CHECK(type("OggS\0\2"s + std::string(22, ' ') + "\1vorbis") == "ogg");
    CHECK(type("\0\0\0 ftypM4A "s) == "m4a");
    CHECK(type("RIFF    WAVE") == "wav");
    CHECK(type("\xFF\xF1\x50") == "aac");
    CHECK(type("\xFF\xFB\x90") == "mp3");
    CHECK(type("ID3") == "mp3");
}
