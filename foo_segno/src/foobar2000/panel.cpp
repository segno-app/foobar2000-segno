#include "foobar2000/the_service.h"
#include "look/measures.h"
#include "ui/frame.h"
#include "window/panel_window.h"

#include <columns_ui-sdk/ui_extension.h>
#include <foobar2000/SDK/advconfig_impl.h>
#include <foobar2000/SDK/cfg_var.h>
#include <foobar2000/SDK/console.h>

#include <set>

// The Columns UI side: the panel, its settings, and the way to foobar2000's shortcuts.
namespace {

constexpr GUID guid_panel = {0x86c0b905, 0xaf75, 0x4077, {0xad, 0x26, 0x12, 0x85, 0x13, 0x9c, 0x4b, 0xf9}};
constexpr GUID guid_queue_open = {0xda3a24c9, 0xf8f4, 0x4c42, {0xa3, 0xa2, 0x24, 0x62, 0x27, 0xfb, 0xac, 0xdb}};
constexpr GUID guid_queue_width = {0x0751862d, 0x858f, 0x481a, {0xa4, 0x79, 0x61, 0x56, 0x37, 0x23, 0xe8, 0xf4}};
constexpr GUID guid_details_folded = {0x8322fe0b, 0x1176, 0x4993, {0xb4, 0x69, 0x4e, 0x45, 0xe9, 0xe1, 0x34, 0xe4}};
constexpr GUID guid_album_order = {0x35d4ad6e, 0xeb2d, 0x4601, {0xbf, 0xb8, 0x2c, 0x8c, 0x23, 0x53, 0x53, 0x13}};
constexpr GUID guid_pages = {0x6c1e7f52, 0x0b8d, 0x4a35, {0x9e, 0x47, 0x2d, 0xb1, 0x58, 0xc3, 0x70, 0xe6}};
constexpr GUID guid_segno_branch = {0x2f94d3a8, 0x71c6, 0x4be0, {0x8a, 0x1d, 0xe5, 0x39, 0x04, 0x6f, 0xb2, 0xc7}};
constexpr GUID guid_pages_as_windows = {0xb05a2e91, 0x4d3f, 0x47c8, {0xa6, 0x72, 0x1c, 0x8e, 0xf0, 0x95, 0x3b, 0xd4}};
constexpr GUID guid_pages_dark = {0x93d7c16e, 0xe82a, 0x4f09, {0xb4, 0x5b, 0x67, 0x20, 0xda, 0x1f, 0x8c, 0x3e}};
constexpr GUID guid_pages_light = {0x4e8b60f7, 0x359c, 0x42d1, {0x97, 0xe8, 0xb3, 0x4a, 0x76, 0x0d, 0xc5, 0x21}};
constexpr GUID guid_newest_first = {0x5e3e3b32, 0xa3a9, 0x4ee0, {0x83, 0x0f, 0xf3, 0x4c, 0xd2, 0x78, 0xe7, 0x4e}};
constexpr GUID guid_by_year = {0x7ad3c085, 0x16f4, 0x4b29, {0x8e, 0x50, 0xc9, 0x1b, 0x62, 0xd7, 0x04, 0xaf}};
constexpr GUID guid_by_year_entry = {0xe1590b7c, 0xa84e, 0x4d62, {0xb3, 0x17, 0x5f, 0x2c, 0x98, 0x0a, 0xd6, 0x43}};

cfg_var_modern::cfg_bool cfg_queue_open(guid_queue_open, false);
cfg_var_modern::cfg_int cfg_queue_width(guid_queue_width, 0); // logical pixels, 0: the usual width
cfg_var_modern::cfg_bool cfg_details_folded(guid_details_folded, false);
cfg_var_modern::cfg_int cfg_album_order(guid_album_order, 0); // as in segno::album_order
cfg_var_modern::cfg_int cfg_pages(guid_pages, 0); // light or dark: as in page_modes
cfg_var_modern::cfg_bool cfg_newest_first(guid_newest_first, false);
cfg_var_modern::cfg_bool cfg_by_year(guid_by_year, false);

segno::album_order order_of(int64_t n) { return n < 0 || n > static_cast<int64_t>(segno::album_order::title) ? segno::album_order::added : static_cast<segno::album_order>(n); }

// scripts/drive.ps1 sets FOO_SEGNO_TEST to words, for panel_options: steered, moving and still.
bool test_word(std::wstring_view word) {
    wchar_t value[64]{};
    GetEnvironmentVariableW(L"FOO_SEGNO_TEST", value, static_cast<DWORD>(std::size(value)));
    return std::wstring_view(value).find(word) != std::wstring_view::npos;
}

enum page_modes : int64_t { as_windows, dark, light };
bool pages_are_light() { return cfg_pages.get() == as_windows ? segno::windows_is_light() : cfg_pages.get() == light; }

std::set<segno::panel_window*> panels; // those that are there

// Preferences > Advanced > Display > Segno (FB-UI-02, FB-UI-12). The SDK's own entries tell nobody that they changed.
class entry : public advconfig_entry_checkbox_v2 {
public:
    entry(const char* name, const GUID& id, double place) : m_name(name), m_id(id), m_place(place) {}
    void get_name(pfc::string_base& out) override { out = m_name; }
    GUID get_guid() override { return m_id; }
    GUID get_parent() override { return guid_segno_branch; }
    double get_sort_priority() override { return m_place; }
    void reset() override { set_state(get_default_state()); }

protected:
    static void tell() {
        for (auto* const p : panels) p->settings_changed();
    }

private:
    const char* const m_name;
    const GUID m_id;
    const double m_place;
};

class pages_entry : public entry {
public:
    pages_entry(const char* name, const GUID& id, page_modes mode) : entry(name, id, static_cast<double>(mode)), m_mode(mode) {}
    bool is_radio() override { return true; }
    bool get_default_state() override { return m_mode == as_windows; }
    bool get_state() override { return cfg_pages.get() == m_mode; }
    void set_state(bool on) override {
        if (!on || get_state()) return; // the one that is chosen instead says so itself
        cfg_pages.set(m_mode);
        tell();
    }

private:
    const page_modes m_mode;
};

class by_year_entry : public entry {
public:
    by_year_entry() : entry("An artist's albums in one list by year, not by kind", guid_by_year_entry, 10) {}
    bool is_radio() override { return false; }
    bool get_default_state() override { return false; }
    bool get_state() override { return cfg_by_year.get(); }
    void set_state(bool on) override {
        if (on == get_state()) return;
        cfg_by_year.set(on);
        tell();
    }
};
advconfig_branch_factory g_segno_branch("Segno", guid_segno_branch, advconfig_entry::guid_branch_display, 0);
service_factory_single_t<pages_entry> g_pages_as_windows("Pages dark or light as Windows", guid_pages_as_windows, as_windows);
service_factory_single_t<pages_entry> g_pages_dark("Dark pages", guid_pages_dark, dark), g_pages_light("Light pages", guid_pages_light, light);
service_factory_single_t<by_year_entry> g_by_year;

// Main thread only. Columns UI makes it and holds a reference to it while its window exists.
class panel : public uie::container_uie_window_v3 {
public:
    const GUID& get_extension_guid() const override { return guid_panel; }
    void get_name(pfc::string_base& out) const override { out = "Segno"; }
    void get_category(pfc::string_base& out) const override { out = "Panels"; }
    unsigned get_type() const override { return uie::type_panel; }

    uie::container_window_v3_config get_window_config() override {
        uie::container_window_v3_config c(L"foo_segno_panel", false, CS_DBLCLKS);
        c.window_styles |= WS_TABSTOP; // so that Tab finds the panel from others
        c.extended_window_styles = 0;  // it holds no controls of its own
        return c;
    }

    LRESULT on_message(HWND wnd, UINT msg, WPARAM wp, LPARAM lp) override {
        try {
            if (msg == WM_CREATE) {
                m_window = std::make_shared<segno::panel_window>(wnd, options(wnd));
                panels.insert(m_window.get());
                return 0;
            }
            const auto window = m_window; // the message may destroy the panel
            if (msg == WM_DESTROY) panels.erase(m_window.get()), m_window.reset();
            else if (window)
                if (const auto r = window->message(msg, wp, lp)) return *r;
        } catch (const std::exception& e) { // Windows does not carry exceptions through a window procedure
            console::print("Segno: ", e.what());
            if (msg == WM_CREATE) return -1;
        }
        return DefWindowProcW(wnd, msg, wp, lp);
    }

private:
    segno::panel_options options(HWND wnd) {
        return {
            .make =
                [wnd](segno::painter& p, std::shared_ptr<segno::post_box> box) {
                    const segno::frame_memory memory{cfg_queue_open.get(), static_cast<float>(cfg_queue_width.get()), cfg_details_folded.get(), order_of(cfg_album_order.get()), cfg_newest_first.get()};
                    auto remember = [](const segno::frame_memory& m) {
                        cfg_queue_open.set(m.queue_open);
                        cfg_queue_width.set(static_cast<int64_t>(m.queue_width));
                        cfg_details_folded.set(m.details_folded);
                        cfg_album_order.set(static_cast<int64_t>(m.order));
                        cfg_newest_first.set(m.newest_first);
                    };
                    return std::make_unique<segno::frame>(p, the_service(), std::move(box), segno::frame_host{.window = wnd, .memory = memory, .remember = remember, .light = pages_are_light, .by_year = [] { return cfg_by_year.get(); }});
                },
            .shortcut =
                [this](WPARAM key) {
                    const auto& host = get_host();
                    return host.is_valid() && host->get_keyboard_shortcuts_enabled() && g_process_keydown_keyboard_shortcuts(key);
                },
            .leave = [wnd] { return g_on_tab(wnd) != nullptr; },
            .least = {segno::measure::panel_least_wide, segno::measure::panel_least_high},
            .steered = test_word(L"steered"),
            .moves = test_word(L"moving") ? std::optional(true) : test_word(L"still") ? std::optional(false) : std::nullopt,
        };
    }

    std::shared_ptr<segno::panel_window> m_window;
};

uie::window_factory<panel> g_panel;

} // namespace
