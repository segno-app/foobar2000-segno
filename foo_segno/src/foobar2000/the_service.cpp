// before windows.h, which the SDK brings
#include <winsock2.h>
#include <ws2ipdef.h>

#include "foobar2000/the_service.h"

#include "foobar2000/playback.h"
#include "foobar2000/version.h"
#include "segno/text.h"

#include <foobar2000/SDK/foobar2000.h>

#include <fstream>

#include <iphlpapi.h>
#include <powrprof.h>

namespace {

std::atomic<segno::bridge_service*> service = nullptr;

// foobar2000's side of the pages
class foobar final : public segno::host {
public:
    void later(std::function<void()> f) override { fb2k::inMainThread(std::move(f)); }
    void problem(const std::string& text) override { console::print("Segno: ", text.c_str()); }

    // As foobar2000's own slider: half of the way is 10 dB.
    float volume() const override {
        return static_cast<float>(std::clamp(std::exp2(playback_control::get()->get_volume() / 10.0), 0.0, 1.0));
    }
    void set_volume(float v) override {
        const double silence = playback_control::volume_mute;
        const double db = v > 0 ? 10 * std::log2(static_cast<double>(v)) : silence;
        playback_control::get()->set_volume(static_cast<float>(std::clamp(db, silence, 0.0)));
    }

    void preferences() override { standard_commands::main_preferences(); }
    void main_menu(int x, int y, const std::wstring& ours, std::function<void()> chosen) override {
        // On a later turn: a command can close the window that asked for the menu.
        fb2k::inMainThread([=] { show_menu(x, y, ours, chosen); });
    }
    void ask(const wchar_t* title, const wchar_t* text, std::function<void()> yes) override {
        const std::string name = segno::utf8(title), words = segno::utf8(text);
        popup_message_v3::query_t question;
        question.title = name.c_str();
        question.msg = words.c_str();
        question.buttons = popup_message_v3::buttonOK | popup_message_v3::buttonCancel;
        question.defButton = popup_message_v3::buttonCancel;
        question.icon = popup_message_v3::iconQuestion;
        question.wndParent = core_api::get_main_window();
        question.reply = fb2k::makeCompletionNotify([yes = std::move(yes)](unsigned button) {
            if (button == popup_message_v3::buttonOK) yes();
        });
        popup_message_v3::get()->show_query(question);
    }

private:
    static void show_menu(int x, int y, const std::wstring& ours, const std::function<void()>& ours_chosen) {
        struct part {
            const wchar_t* name;
            const GUID& root;
            mainmenu_manager::ptr commands;
        };
        part parts[] = {{L"&File", mainmenu_groups::file, {}},         {L"&Edit", mainmenu_groups::edit, {}},
                        {L"&View", mainmenu_groups::view, {}},         {L"&Playback", mainmenu_groups::playback, {}},
                        {L"&Library", mainmenu_groups::library, {}}, {L"&Help", mainmenu_groups::help, {}}};
        constexpr UINT ids = 4096; // for each part
        constexpr UINT id_of_ours = static_cast<UINT>(std::size(parts)) * ids + 1;
        const HMENU menu = CreatePopupMenu();
        if (!ours.empty()) {
            std::wstring text; // a name's "&" is no shortcut
            for (const wchar_t c : ours) text.append(c == L'&' ? 2 : 1, c);
            AppendMenuW(menu, MF_STRING, id_of_ours, text.c_str());
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        }
        UINT first = 1;
        for (auto& p : parts) {
            const HMENU popup = CreatePopupMenu();
            p.commands = mainmenu_manager::get();
            p.commands->instantiate(p.root);
            p.commands->generate_menu_win32(popup, first, ids, mainmenu_manager::flag_show_shortcuts);
            AppendMenuW(menu, MF_POPUP | MF_STRING, reinterpret_cast<UINT_PTR>(popup), p.name);
            first += ids;
        }
        const HWND owner = core_api::get_main_window();
        SetForegroundWindow(owner); // or a click elsewhere does not close it
        constexpr UINT how = TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON;
        const auto chosen = static_cast<UINT>(TrackPopupMenu(menu, how, x, y, 0, owner, nullptr));
        DestroyMenu(menu);
        if (chosen == id_of_ours) ours_chosen();
        else if (chosen) parts[(chosen - 1) / ids].commands->execute_command((chosen - 1) % ids);
    }
};

std::filesystem::path native(const char* path) {
    pfc::string8 out;
    filesystem::g_get_native_path(path, out);
    return segno::wide(out.get_ptr());
}

std::string from_registry(const wchar_t* name) {
    wchar_t text[256]{};
    DWORD size = sizeof text;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", name, RRF_RT_REG_SZ, nullptr, text, &size)) return {};
    return segno::utf8(text);
}

std::filesystem::path folder() { return native(core_api::pathInProfile("foo_segno")); }

// Into segno.log, in the form of its other lines: foobar2000's console goes with it, so nobody can read there what is said at the end.
void to_log(const std::string& line) {
    const auto now = std::chrono::floor<std::chrono::microseconds>(std::chrono::system_clock::now());
    std::ofstream(folder() / "segno.log", std::ios::app | std::ios::binary) << std::format("{:%FT%TZ}  INFO foo_segno: {}\n", now, line);
}

segno::component_facts facts() {
    segno::component_facts f;
    f.version = segno_version;
    wchar_t computer[256]{};
    DWORD size = static_cast<DWORD>(std::size(computer));
    if (GetComputerNameExW(ComputerNameDnsHostname, computer, &size)) f.computer = segno::utf8(computer);
    f.model = from_registry(L"SystemProductName");
    SYSTEM_POWER_STATUS power{};
    constexpr BYTE no_battery = 128, unknown = 255;
    f.laptop = GetSystemPowerStatus(&power) && power.BatteryFlag != unknown && !(power.BatteryFlag & no_battery);
    f.folder = folder();
    return f;
}

// ---- Sleep and the network. Windows calls these on threads of its own.
HPOWERNOTIFY power_events = nullptr;
HANDLE network_events = nullptr;

ULONG CALLBACK on_power(void*, ULONG type, void*) {
    if (auto* s = the_service_if_made()) {
        if (type == PBT_APMSUSPEND) s->sleeps();
        else if (type == PBT_APMRESUMEAUTOMATIC) s->woke();
    }
    return ERROR_SUCCESS;
}
void CALLBACK on_address(void*, MIB_UNICASTIPADDRESS_ROW*, MIB_NOTIFICATION_TYPE type) {
    if (type != MibAddInstance) return;
    if (auto* s = the_service_if_made()) s->woke();
}

class life : public initquit {
public:
    void on_init() override {
        remove_left_playlist();
        the_service();
        static DEVICE_NOTIFY_SUBSCRIBE_PARAMETERS to{on_power, nullptr};
        if (PowerRegisterSuspendResumeNotification(DEVICE_NOTIFY_CALLBACK, &to, &power_events) != ERROR_SUCCESS) power_events = nullptr;
        if (NotifyUnicastIpAddressChange(AF_UNSPEC, on_address, nullptr, FALSE, &network_events) != NO_ERROR) network_events = nullptr;
    }
    void on_quit() override {
        if (network_events) CancelMibChangeNotify2(network_events);
        if (power_events) PowerUnregisterSuspendResumeNotification(power_events);
        using clock = std::chrono::steady_clock;
        const auto begin = clock::now();
        the_playback().leave();
        const auto left = clock::now();
        the_service().quit(1900); // FB-Q-03: 2 s
        const auto over = clock::now();
        const auto ms = [](clock::duration d) { return std::chrono::duration_cast<std::chrono::milliseconds>(d).count(); };
        if (over - begin > std::chrono::seconds(1))
            to_log(std::format("the end took {} ms for the sound and {} ms for Segno", ms(left - begin), ms(over - left)));
    }
};
FB2K_SERVICE_FACTORY(life);

} // namespace

segno::bridge_service* the_service_if_made() { return service; }

segno::bridge_service& the_service() {
    if (auto* s = service.load()) return *s;
    static foobar host;
    const auto dll = native(core_api::get_my_full_path()).parent_path() / L"segno_bridge.dll";
    const auto bridge = segno::load_bridge(dll.wstring());
    if (!bridge)
        host.problem("segno_bridge.dll is missing beside foo_segno.dll, or belongs to another version. Install the component again.");
    service = new segno::bridge_service(host, the_playback(), bridge, facts());
    return *service;
}
