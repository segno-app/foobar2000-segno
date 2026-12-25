#include "frame_window.h"
#include "sheet.h"
#include "ui/dialog.h"
#include "ui/djs.h"
#include "ui/facts.h"
#include "ui/queues.h"

using namespace segno;

namespace {

constexpr point djs{1282, 24}, queues{1322, 24};
// Shuffle and Repeat in the player bar.
constexpr float transport_middle = (1400 - 312 - measure::player_wave_least) / 2 + 96;
constexpr point dislike{transport_middle - 80, 900 - measure::player / 2}, skip{transport_middle + 80, 900 - measure::player / 2};
// Rows of 52 below the head; the DJs have a second line there.
constexpr point dj_row(int n) { return {1282, 24 + 18 + 4 + 14 + 20 + 16 + 6 + 52 * (static_cast<float>(n) + 0.5f)}; }
constexpr point queue_row(int n) { return {1100, 24 + 18 + 4 + 14 + 20 + 6 + 52 * (static_cast<float>(n) + 0.5f)}; }

std::wstring rows_of(const flyout_content& all) {
    std::wstring words;
    for (const auto& r : all.rows) words += (r.lit ? L"*" : L"") + r.words + L" | " + r.below + L", ";
    return words;
}
std::wstring tip_at(bench& b, point at) {
    b.f.pointer(at), b.f.step(at_once);
    return b.f.tip().words;
}

} // namespace

TEST(dj_plays, "REQ-QUE-06, design guide §6: a DJ is chosen in its menu, has the colour there, and its name stands beside its button") {
    bench b;
    CHECK(tip_at(b, djs) == L"DJ" && tip_at(b, queues) == L"Queues");
    b.click(djs);
    b.settle();
    b.click(dj_row(2));
    CHECK(b.segno.count("dj energy") == 1);
    b.settle();
    const float wide = dj_words(b.f.tools());
    CHECK(wide > 20 && tip_at(b, {djs.x - wide, djs.y}) == L"DJ: Energy" && tip_at(b, {djs.x - wide - 40, djs.y}) == L"Menu" && tip_at(b, queues) == L"Queues");
    dj_list all(b.f.tools());
    all.load(b.f.tools().alive, [] {});
    b.settle();
    CHECK(rows_of(all.content()).find(L"bolt") == std::wstring::npos && all.content().rows[2].lit && all.content().rows[2].checked && !all.content().rows[0].lit);
}

TEST(dj_fails, "Design guide §7: the DJ menu says why it is empty, and keeps what it had") {
    bench b;
    b.segno.library = stand_in::mood::fails;
    dj_list all(b.f.tools());
    all.load(b.f.tools().alive, [] {});
    b.settle();
    CHECK(all.content().rows.empty() && !all.content().note.empty());
    b.segno.library = stand_in::mood::answers;
    all.load(b.f.tools().alive, [] {});
    b.settle();
    b.segno.library = stand_in::mood::fails;
    all.load(b.f.tools().alive, [] {});
    b.settle();
    CHECK(all.content().rows.size() == 5 && all.content().note.empty());
}

TEST(dj_skips, "REQ-QUE-07, design guide §11: while a DJ plays, Dislike and Skip Album stand in the places of Shuffle and Repeat, and wait until it has gone on") {
    bench b;
    CHECK(tip_at(b, dislike) == L"Shuffle" && !b.f.command({VK_RIGHT, true, true}) && !b.f.command({VK_RIGHT, true, true, false, true}) && b.segno.count("skip") == 0);
    b.segno.play_dj("liked");
    b.settle();
    CHECK(tip_at(b, dislike) == L"Dislike: skip this album and never play it on Liked" && tip_at(b, skip) == L"Skip album (Ctrl+Alt+Right)");
    b.click(skip), b.click(skip), b.click(dislike);
    b.f.command({VK_RIGHT, true, true});
    CHECK(b.segno.count("skip album") == 1 && b.segno.count("dislike") == 0 && tip_at(b, skip).empty());
    b.settle();
    CHECK(tip_at(b, skip).starts_with(L"Skip album"));
    b.f.command({VK_RIGHT, true, true});
    CHECK(b.segno.count("skip album") == 2);
    b.settle();
    const std::string album = b.segno.now.now->album_id;
    b.click(dislike);
    CHECK(b.segno.count("dislike " + album) == 1 && b.segno.count("shuffle") == 0 && b.segno.count("repeat") == 0);
    // Undo stands in the line about it, for eight seconds.
    b.settle();
    b.f.enter(true);
    CHECK(b.f.key({VK_SPACE}) && b.segno.count("undo liked " + album) == 1);
}

TEST(queues_rows, "REQ-QUE-05, design guide §6: each queue says when it was played, the live one has the mark, and choosing it does nothing") {
    bench b;
    b.segno.queues[0].played_at -= 30 * 60 * 1000; // when it began: it plays on
    const auto all = queues_of(b.f.tools(), [] {});
    CHECK(rows_of(all) == L"*The Long Red Hour, Night Swim | now, Sunday walk | 17 minutes ago, Terraces | 3 hours ago, Queue | 3 days ago, "
        || rows_of(all).find(L"Terraces | yesterday") != std::wstring::npos); // just after midnight
    CHECK(all.rows[0].sign && !all.rows[0].below_sign && all.rows[1].below_sign && all.rows[1].tip == L"Pixel 9" && all.rows[2].tip == L"This PC" && !all.rows[3].below_sign);
    CHECK(!all.rows[0].sign_away);
    b.segno.now.elsewhere = L"Pixel 9";
    CHECK(queues_of(b.f.tools(), [] {}).rows[0].sign_away); // in the second ink (§5)
    b.segno.now.elsewhere.clear();
    b.click(queues);
    b.click(queue_row(0));
    CHECK(b.segno.count("go on") == 0);
    b.click(queues);
    b.click(queue_row(1));
    CHECK(b.segno.count("go on q-road") == 1);
}

TEST(queues_strip, "REQ-QUE-05, design guide §6: played albums are faint, and the one it goes on in has a ring and a bar for how far it got") {
    bench b;
    sheet s(200, 52);
    b.p.use(s.dc.Get());
    const paints c = neutral_paints(false);
    b.segno.queues[1].shown_from = 0;
    const auto row = queues_of(b.f.tools(), [] {}).rows[1];
    s.draw([&] { row.end(b.p, c, {0, 0, 194, 52}); });
    const float cover = 30 + 4;
    const int bar = 26 + 15 + 5;
    CHECK(s.green(static_cast<int>(2 * cover) + 3, bar) > 150);  // three of its eight songs
    CHECK(s.green(static_cast<int>(2 * cover) + 25, bar) < 100 && s.green(static_cast<int>(2 * cover) + 25, bar) > 20);
    CHECK(s.green(static_cast<int>(cover) + 3, bar) < 5 && s.green(static_cast<int>(3 * cover) + 3, bar) < 5);
    CHECK(s.green(static_cast<int>(2 * cover) + 15, 26 - 17) > 150 && s.green(static_cast<int>(cover) + 15, 26 - 17) < 60); // the ring
}

TEST(queue_new, "REQ-QUE-05: New Queue and saving are off while nothing is queued, in the menu and by key") {
    bench b;
    auto all = queues_of(b.f.tools(), [] {});
    CHECK(all.commands.size() == 2 && all.commands[0].run && all.commands[1].run && all.commands[0].aside == L"Ctrl+Backspace");
    CHECK(b.f.command({VK_BACK, true}) && b.segno.count("new queue") == 1);
    b.settle();
    all = queues_of(b.f.tools(), [] {});
    CHECK(!all.commands[0].run && !all.commands[1].run);
    b.f.command({VK_BACK, true}), b.f.command({'S', true});
    CHECK(b.segno.count("new queue") == 1 && !b.f.key({VK_ESCAPE}));
}

TEST(queue_start_dj, "Design guide §7: the empty queue offers the DJs") {
    bench b({.queue_open = true});
    b.segno.empty();
    b.settle();
    for (float y = 100; y < 800 && !b.segno.count("djs"); y += 10) b.click({1230, y}); // down the middle of the column
    CHECK(b.segno.count("djs") == 1 && b.f.key({VK_ESCAPE}));
}

TEST(name_of_queue, "REQ-QUE-05: a new playlist is named after the albums of the queue, or after the day") {
    stand_in s;
    CHECK(name_for(s.live(), 0) == L"The Long Red Hour, Night Swim");
    s.play(service::song_ids{{"a-red-1", "a-06-1", "a-23-1", "a-23-2"}}, 0, 0);
    CHECK(name_for(s.live(), 0) == L"The Long Red Hour + 2 more");
    s.empty();
    CHECK(name_for(s.live(), 1794600000) == L"Queue 2026-11-13");
}

TEST(gone_by_finer, "Design guide §8: on the same day a queue's time has minutes and hours") {
    std::tm noon{.tm_hour = 12, .tm_mday = 13, .tm_mon = 10, .tm_year = 126, .tm_isdst = -1};
    const std::time_t now = std::mktime(&noon);
    const auto ago = [&](int minutes) { return gone_by((static_cast<int64_t>(now) - int64_t{minutes} * 60) * 1000, now, true); };
    CHECK(ago(0) == L"now" && ago(1) == L"a minute ago" && ago(59) == L"59 minutes ago" && ago(60) == L"an hour ago" && ago(300) == L"5 hours ago" && ago(24 * 60) == L"yesterday");
}

// ---- The dialog -------------------------------------------------------------------------------------------------------

TEST(save_queue_asks, "REQ-QUE-05: saving asks for the name, which is there to type over; a failure stays with its reason, and Save can be pressed again") {
    frame_window w;
    w.key('S', {VK_CONTROL});
    CHECK(GetFocus() == w.box() && w.in_box() == L"The Long Red Hour, Night Swim");
    DWORD from = 0, to = 0;
    SendMessageW(w.box(), EM_GETSEL, reinterpret_cast<WPARAM>(&from), reinterpret_cast<LPARAM>(&to));
    CHECK(from == 0 && to == w.in_box().size());
    for (const wchar_t* c = L"  Road "; *c; ++c) SendMessageW(w.box(), WM_CHAR, static_cast<WPARAM>(*c), 0);
    w.segno.saving = outcome::no_answer;
    w.key(VK_RETURN);
    w.settle();
    CHECK(w.segno.count("save q Road") == 1 && w.in_box() == L"  Road ");
    w.segno.saving = outcome::done;
    w.key(VK_RETURN), w.key(VK_RETURN);
    w.settle();
    CHECK(w.segno.count("save q Road") == 2 && GetFocus() == w.window && w.in_box().empty()); // it is the search again
}

TEST(save_queue_empty, "REQ-QUE-05: without a name nothing is saved, and Esc ends the question") {
    frame_window w;
    w.key('S', {VK_CONTROL});
    SendMessageW(w.box(), WM_CHAR, L' ', 0);
    w.key(VK_RETURN);
    CHECK(w.segno.count("save") == 0 && GetFocus() == w.box());
    w.key(VK_ESCAPE);
    CHECK(GetFocus() == w.window);
    w.key('S', {VK_CONTROL});
    CHECK(w.in_box() == L"The Long Red Hour, Night Swim");
}

TEST(dialog_alone, "Design guide §7: while a question is open nothing behind it answers, neither to mouse nor to keys") {
    bench b;
    b.f.open(section::albums);
    b.settle();
    int done = 0;
    b.f.tools().ask({.title = L"Sure?", .lines = {L"Gone is gone."}, .button = L"Do it",
        .run = [&](std::wstring, service::life, told then) { ++done, then(outcome::done); }, .fault = [](outcome) { return L""; }});
    b.settle();
    b.click(queues), b.click({100, 200});
    b.f.command({'N', true, true}), b.f.go(-1);
    CHECK(b.f.can_go(-1) && b.f.tab(true) && b.f.key({VK_RETURN}) && done == 0 && !b.f.key({VK_ESCAPE})); // Cancel is the last
    b.f.tools().ask({.title = L"Sure?", .button = L"Do it", .run = [&](std::wstring, service::life, told then) { ++done, then(outcome::done); }, .fault = [](outcome) { return L""; }});
    b.settle();
    CHECK(b.f.tab(false) && b.f.key({VK_RETURN}) && done == 1);
    b.settle();
    CHECK(!b.f.key({VK_ESCAPE}) && b.segno.count("album ") == 0);
}

TEST(dj_skips_in_now_playing, "REQ-QUE-07: in Now Playing too the key and the button are one press until the DJ has gone on") {
    bench b;
    b.segno.play_dj("liked");
    b.f.show_now_playing(true);
    b.settle();
    b.f.command({VK_RIGHT, true, true});
    const auto offered = [&] { // somewhere in the line of Play
        for (float x = 700; x < 1000; x += 20)
            if (tip_at(b, {x, 732}).starts_with(L"Skip album")) return true;
        return false;
    };
    CHECK(b.segno.count("skip album") == 1 && !offered());
    b.settle();
    CHECK(offered());
    b.f.command({VK_RIGHT, true, true});
    CHECK(b.segno.count("skip album") == 2);
}

TEST(dj_waits_once, "REQ-QUE-07: until the DJ has gone on its two buttons wait in the player bar and in Now Playing alike") {
    bench b;
    b.segno.play_dj("liked");
    b.settle();
    b.segno.delay = 100;
    b.f.command({VK_RIGHT, true, true});
    b.f.show_now_playing(true);
    b.pass(0.5f);
    b.f.command({VK_RIGHT, true, true});
    CHECK(b.segno.count("skip album") == 1);
}

TEST(command_held, "REQ-QUE-05, REQ-QUE-07: a key that is held skips one album, begins one queue and asks for one name") {
    bench b;
    const auto held = [&](key_press k) {
        k.again = true;
        return b.f.command(k);
    };
    b.segno.play_dj("liked");
    b.settle();
    CHECK(held({VK_RIGHT, true, true}) && held({VK_BACK, true}) && held({'S', true}));
    b.settle();
    CHECK(b.segno.count("skip album") == 0 && b.segno.count("new queue") == 0);
    CHECK(b.f.command({VK_BACK, true}) && b.segno.count("new queue") == 1); // no dialog is open
}

TEST(button_held, "REQ-QUE-07: Enter or Space held on Dislike or Skip Album is one press") {
    bench b;
    b.segno.play_dj("liked");
    b.settle();
    transport t(b.f.tools(), {});
    t.follow();
    for (const int button : {0, 4})
        for (const unsigned code : {VK_RETURN, VK_SPACE}) {
            t.focus(button);
            CHECK(t.key({.code = code, .again = true}));
        }
    b.settle();
    CHECK(b.segno.count("skip album") == 0 && b.segno.count("dislike") == 0);
    CHECK(t.key({VK_RETURN}));
    b.settle();
    CHECK(b.segno.count("skip album") == 1);
}

TEST(news_undo, "REQ-QUE-07: Undo stands for eight seconds, once, and is no Try Again nor the other way round") {
    bench b;
    b.segno.play_dj("liked");
    news n(b.f.tools());
    n.lay(0, 1400, 800);
    n.focus(0);
    b.segno.said = L"“Terraces” will not play on Liked again";
    b.segno.can_undo = service::dislike{"liked", "a-green"};
    n.changed(change::notice);
    CHECK(n.stops() == 1 && near_to(n.step({1}), 7));
    n.step({7});
    CHECK(!n.seen());
    b.segno.state = connection::no_answer;
    n.changed(change::connection);
    CHECK(n.key({VK_RETURN}) && b.segno.count("try again") == 1 && b.segno.count("undo") == 0);
    n.changed(change::notice);
    CHECK(n.key({VK_RETURN}) && b.segno.count("undo liked a-green") == 1 && b.segno.count("try again") == 1);
    n.step({0.1f});
    CHECK(n.seen() && n.key({VK_RETURN}) && b.segno.count("undo") == 1); // now it says that Segno does not answer
}
TEST(dialog_ends, "Design guide §7: a question is answered once, and then the keyboard is where it was before") {
    bench b;
    for (int i = 0; i < 9; ++i) b.f.tab(false); // Show Queue
    int asked = 0;
    told answer;
    b.f.tools().ask({.title = L"Sure?", .button = L"Do it", .run = [&](std::wstring, service::life, told then) { ++asked, answer = then; }, .fault = [](outcome) { return L"No."; }});
    b.settle();
    b.f.tab(true);
    b.f.key({VK_RETURN}), b.f.key({VK_RETURN});
    CHECK(asked == 1);
    answer(outcome::no_answer);
    b.settle();
    b.f.key({VK_RETURN});
    CHECK(asked == 2);
    answer(outcome::done);
    b.settle();
    CHECK(b.f.key({VK_SPACE}) && b.remembered.queue_open);
}