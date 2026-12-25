#include "foobar2000/the_service.h"
#include "look/measures.h"
#include "ui/frame.h"
#include "window/panel_window.h"

#include <columns_ui-sdk/ui_extension.h>
#include <foobar2000/SDK/cfg_var.h>
#include <foobar2000/SDK/console.h>

// The Columns UI side: the panel, its settings, and the way to foobar2000's shortcuts.
namespace {

constexpr GUID guid_panel = {0x86c0b905, 0xaf75, 0x4077, {0xad, 0x26, 0x12, 0x85, 0x13, 0x9c, 0x4b, 0xf9}};
constexpr GUID guid_queue_open = {0xda3a24c9, 0xf8f4, 0x4c42, {0xa3, 0xa2, 0x24, 0x62, 0x27, 0xfb, 0xac, 0xdb}};
constexpr GUID guid_queue_width = {0x0751862d, 0x858f, 0x481a, {0xa4, 0x79, 0x61, 0x56, 0x37, 0x23, 0xe8, 0xf4}};
constexpr GUID guid_details_folded = {0x8322fe0b, 0x1176, 0x4993, {0xb4, 0x69, 0x4e, 0x45, 0xe9, 0xe1, 0x34, 0xe4}};
constexpr GUID guid_album_order = {0x35d4ad6e, 0xeb2d, 0x4601, {0xbf, 0xb8, 0x2c, 0x8c, 0x23, 0x53, 0x53, 0x13}};

cfg_var_modern::cfg_bool cfg_queue_open(guid_queue_open, false);
cfg_var_modern::cfg_int cfg_queue_width(guid_queue_width, 0); // logical pixels, 0: the usual width
cfg_var_modern::cfg_bool cfg_details_folded(guid_details_folded, false);
cfg_var_modern::cfg_int cfg_album_order(guid_album_order, 0); // as in segno::album_order

segno::album_order order_of(int64_t n) { return n < 0 || n > static_cast<int64_t>(segno::album_order::title) ? segno::album_order::added : static_cast<segno::album_order>(n); }

// scripts/drive.ps1 sets FOO_SEGNO_TEST to words, for panel_options: steered, moving and still.
bool test_word(std::wstring_view word) {
    wchar_t value[64]{};
    GetEnvironmentVariableW(L"FOO_SEGNO_TEST", value, static_cast<DWORD>(std::size(value)));
    return std::wstring_view(value).find(word) != std::wstring_view::npos;
}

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
                return 0;
            }
            const auto window = m_window; // the message may destroy the panel
            if (msg == WM_DESTROY) m_window.reset();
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
                    const segno::frame_memory memory{cfg_queue_open.get(), static_cast<float>(cfg_queue_width.get()), cfg_details_folded.get(), order_of(cfg_album_order.get())};
                    auto remember = [](const segno::frame_memory& m) {
                        cfg_queue_open.set(m.queue_open);
                        cfg_queue_width.set(static_cast<int64_t>(m.queue_width));
                        cfg_details_folded.set(m.details_folded);
                        cfg_album_order.set(static_cast<int64_t>(m.order));
                    };
                    return std::make_unique<segno::frame>(p, the_service(), std::move(box), wnd, memory, remember, segno::windows_is_light);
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
