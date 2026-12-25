#include "ui/sign_in_page.h"

#include "look/measures.h"
#include "ui/frame_layout.h"

#include <cmath>

namespace segno {

using namespace measure;

namespace {

// The waveform of no song, only a picture: parts of different strength, beats, and some chance that is the same every time.
std::vector<float> made_up_waveform() {
    constexpr float parts[][2] = {{0, .52f}, {.07f, .74f}, {.2f, .84f}, {.31f, .95f}, {.44f, .76f}, {.55f, .87f}, {.63f, .97f}, {.78f, .7f}, {.84f, .98f}, {.95f, .62f}, {1.01f, 0}};
    long long chance = 19;
    std::vector<float> values;
    for (int k = 0; k < wave_values; ++k) {
        const float t = static_cast<float>(k) / wave_values;
        size_t i = 0;
        while (parts[i + 1][0] <= t) ++i;
        chance = chance * 16807 % 2147483647;
        const float swell = lerp(parts[i][1], parts[i + 1][1], .25f * (t - parts[i][0]) / (parts[i + 1][0] - parts[i][0]));
        const float beat = k % 4 == 0 ? 1.03f : k % 2 ? .91f : .96f;
        const float v = swell * beat * (.88f + .16f * static_cast<float>(chance) / 2147483647.f) * std::min({1.f, (1 - t) / .06f, .45f + t / .03f});
        values.push_back(std::pow(std::clamp(v, .2f, 1.f), 3.f));
    }
    return values;
}

const wchar_t* words_of(sign_in_fault f) {
    switch (f) {
    case sign_in_fault::bad_address: return L"This is not a server address. Example: https://music.example:7440";
    case sign_in_fault::not_segno: return L"There is no Segno server at this address.";
    case sign_in_fault::no_answer: return L"No Segno server answers at this address.";
    case sign_in_fault::wrong_credentials: return L"The user name or password is wrong.";
    case sign_in_fault::too_many_attempts: return L"Too many attempts. Try again in a few minutes.";
    case sign_in_fault::app_too_old: return L"This app is too old for your Segno server. Update this app.";
    case sign_in_fault::server_too_old: return L"Your Segno server is too old for this app. Update Segno on your server.";
    default: return L"Signing in did not work. Try again.";
    }
}

} // namespace

sign_in_page::sign_in_page(const page_tools& t, std::function<void()> menu, std::function<void(int)> take)
    : m_tools(t), m_take(std::move(take)),
      m_fields{text_field{t, L"Server address", L"https://music.example:7440", false, {[this] { enter(); }, [this] { cancel(); }, [this] { m_take(address); }}},
          text_field{t, L"User name", L"", false, {[this] { enter(); }, [this] { cancel(); }, [this] { m_take(user); }}},
          text_field{t, L"Password", L"", true, {[this] { enter(); }, [this] { cancel(); }, [this] { m_take(password); }}}},
      m_doing(*this), m_menu(std::move(menu)), m_wave(made_up_waveform()) {
    // The fields first: their numbers are their stops.
    consist_of({&m_fields[address], &m_fields[user], &m_fields[password], &m_doing, &m_menu});
}

void sign_in_page::open(bool on) {
    if (on == m_open) return;
    m_open = on;
    m_running = false;
    m_wrong = on && m_tools.segno.signed_out_there() ? password : -1;
    if (m_wrong >= 0) m_fault = L"This PC was signed out at Segno. Sign in again.";
    for (auto& f : m_fields) on ? f.open() : f.close();
    place(area());
}

int sign_in_page::first_empty() const {
    int i = 0;
    while (i < field_count && !m_fields[static_cast<size_t>(i)].text().empty()) ++i;
    return i;
}

void sign_in_page::begin() { m_take(std::min<int>(first_empty(), password)); }

void sign_in_page::enter() {
    if (const int empty = first_empty(); empty < field_count) m_take(empty);
    else sign_in();
}

void sign_in_page::run(bool on) {
    m_running = on;
    m_turn = 0;
    for (auto& f : m_fields) f.lock(on);
}

void sign_in_page::sign_in() {
    if (m_running || first_empty() < field_count) return;
    m_wrong = -1;
    run(true);
    m_tools.segno.sign_in(m_fields[address].text(), m_fields[user].text(), m_fields[password].text(), alive(),
        m_tools.arrives<sign_in_fault>(alive(), [this](sign_in_fault f) {
            if (!m_running) return;
            run(false);
            if (f != sign_in_fault::none) failed(f); // else the frame closes this page
        }));
}

void sign_in_page::cancel() {
    if (!m_running) return;
    m_tools.segno.cancel_sign_in();
    run(false); // Cancel is gone: the button above it has the keyboard
}

void sign_in_page::failed(sign_in_fault f) {
    using enum sign_in_fault;
    const bool who = f == wrong_credentials || f == too_many_attempts || f == other; // else it is the server
    m_wrong = who ? password : address;
    m_fault = words_of(f);
    m_fields[password].text(L""); // what was typed stays, except this
    m_take(m_wrong);
}

bool sign_in_page::key(const key_press& k) {
    if (k.code == VK_ESCAPE && k.plain() && m_running) return cancel(), true;
    return page::key(k);
}

// ---- Places and time --------------------------------------------------------------------------------------------------

void sign_in_page::place(const rect& r) {
    part::place(r);
    const float high = height(r) + caption;
    const float top = std::max(sign_in_least, std::round((high - sign_in_high) * sign_in_share)) - caption;
    m_form = at(std::round((width(r) - sign_in_wide) / 2), top, sign_in_wide, sign_in_high);
    m_scroll.place({r.left, r.top, r.right - scroll_bar_reach, r.bottom}, std::max(m_form.bottom + (m_running ? button : 0) + page_top, 0.f));
    step({0, false});
    const float y = m_form.top + sign_in_fields + static_cast<float>(field_count) * (20 + field_name_gap + field_high + field_message);
    m_doing.lay(at(m_form.left, y + 10, sign_in_wide, field_high));
    m_menu.lay(lay_out_bar({0, 0, width(r), bar}, {}).tools[static_cast<size_t>(tool::show_queue)]); // the last place of the bar
}

float sign_in_page::step(passed t) {
    const float next = page::step(t);
    if (!m_open) return never;
    for (int i = 0; i < field_count; ++i) {
        const float y = m_form.top + sign_in_fields + 20 + field_name_gap + static_cast<float>(i) * (20 + field_name_gap + field_high + field_message);
        m_fields[static_cast<size_t>(i)].show(at(m_form.left, y, sign_in_wide, field_high), m_scroll.y());
    }
    m_can = !m_running && first_empty() == field_count;
    if (!m_running) return next;
    m_turn = std::fmod(m_turn + t.seconds / sign_in_turn, 1.f);
    return t.at_once ? next : 0; // without animations the ring stands still
}

light_place sign_in_page::light() const {
    const float w = width(area()), high = height(area()) + caption;
    return {.middle = {w / 2, 1.08f * high - caption}, .reach = {0.6f * w, 0.6f * high}, .foot = false};
}

// ---- Drawing ----------------------------------------------------------------------------------------------------------

void sign_in_page::draw(painter& p, const paints& c) {
    draw_waveform(p, c);
    page::draw(p, c);
}

void sign_in_page::draw_words(painter& p, const paints& c) {
    const rect& f = m_form;
    float y = f.top;
    draw_logo(p, c, at(centre(f).x - logo / 2, y, logo, logo));
    y += logo + 24;
    p.text(type::welcome, L"Welcome to Segno", {f.left, y - 4, f.right, y + 44}, c.ink, side::middle);
    y += 40 + 4;
    p.text(type::body, L"Sign in to your Segno server.", {f.left, y, f.right, y + 20}, c.ink_secondary, side::middle);
    if (m_wrong < 0) return;
    const rect& r = m_fields[static_cast<size_t>(m_wrong)].area();
    p.text(type::minor, m_fault, {r.left, r.bottom + 5, r.right + sign_in_wide / 4, r.bottom + 21}, c.fault);
}

// Segno's sign, nine columns of bars, in the 256ths of its picture: column, top, foot.
void sign_in_page::draw_logo(painter& p, const paints& c, const rect& r) const {
    constexpr float upper[][3] = {{0, 67, 112}, {1, 47, 130}, {2, 39, 139}, {3, 34, 75}, {3, 102, 144}, {4, 33, 73}, {4, 106, 148}, {5, 34, 76}, {5, 110, 153}, {6, 39, 99}, {7, 49, 103}, {8, 68, 103}};
    constexpr float lower[][3] = {{6, 115, 216}, {7, 123, 208}, {8, 140, 192}, {0, 152, 183}, {1, 152, 205}, {2, 152, 215}, {3, 178, 219}, {4, 180, 220}, {5, 179, 219}};
    const float unit = width(r) / 256;
    const auto bars = [&](std::span<const float[3]> all) {
        std::vector<rect> made;
        for (const auto& b : all) made.push_back({r.left + (58 + 16 * b[0]) * unit, r.top + b[1] * unit, r.left + (68 + 16 * b[0]) * unit, r.top + b[2] * unit});
        return made;
    };
    p.box(r, width(r) * 0.22f, c.plate);
    p.edge(r, width(r) * 0.22f, p.hairline(), c.cover_edge);
    p.boxes(bars(upper), 5 * unit, c.accent, c.ink);
    p.boxes(bars(lower), 5 * unit, c.ink, c.accent);
}

void sign_in_page::draw_waveform(painter& p, const paints& c) const {
    const rect& r = area();
    const float high = std::min(playing_wave_most - 6, r.bottom - m_form.bottom - page_top * 2);
    if (high <= 0) return;
    const float pitch = width(r) / static_cast<float>(m_wave.size()), wide = pitch * wave_floor_bar;
    std::vector<rect> bars;
    for (size_t k = 0; k < m_wave.size(); ++k) {
        const float x = r.left + static_cast<float>(k) * pitch + (pitch - wide) / 2;
        bars.push_back({x, r.bottom - std::max(wide, m_wave[k] * high), x + wide, r.bottom + wide});
    }
    p.boxes(bars, wide / 2, c.wave_top, c.wave_foot);
}

void sign_in_page::doing::lay(const rect& r) {
    m_buttons[0].at = r;
    m_buttons[1].at = at(centre(r).x - 50, r.bottom + 8, 100, button);
    place({r.left, r.top, r.right, m_buttons[1].at.bottom});
}

void sign_in_page::doing::draw(painter& p, const paints& c) {
    const rect& r = m_buttons[0].at;
    const bool lit = of.m_can || of.m_running;
    m_buttons[0].on = of.m_can;
    m_buttons[1].on = of.m_running;
    p.box(r, corner, lit ? c.accent : c.plate_on);
    if (of.m_can) draw_pointed(p, 0, r, corner, c.plate_on);
    if (of.m_running) p.ring(centre(r), 9, 2.5f, 0.28f, c.on_accent, of.m_turn);
    else p.text(type::strong, L"Sign in", r, lit ? c.on_accent : c.ink_faint, side::middle);
    if (stop() == 0) p.edge(grown(r, 3), corner + 3, focus_line, c.ink);
    if (!of.m_running) return;
    draw_plate(p, c, 1, false);
    p.text(type::body, L"Cancel", m_buttons[1].at, c.ink_button, side::middle);
}

void sign_in_page::menu_button::draw(painter& p, const paints& c) {
    constexpr wchar_t sign_menu = 0xE700;
    draw_plate(p, c, 0, false);
    p.icon(sign_menu, centre(m_buttons[0].at), sign, c.ink_button);
}

} // namespace segno
