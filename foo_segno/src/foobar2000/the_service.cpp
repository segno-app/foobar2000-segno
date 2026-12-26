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
visualisation_stream_v2::ptr sound_stream;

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

    segno::foobar_menus menus() override;
    std::optional<segno::menu_item> context_menu(const std::vector<segno::foobar_item>& items) override;
    // Four bands of the sound that is heard now, 0 to 1.
    bool levels(std::array<float, 4>& out) const override {
        if (!playback_control::get()->is_playing()) return false;
        if (sound_stream.is_empty()) visualisation_manager::get()->create_stream(sound_stream, visualisation_manager::KStreamFlagNewFFT);
        double now = 0;
        audio_chunk_fast_impl chunk;
        if (sound_stream.is_empty() || !sound_stream->get_absolute_time(now) || !sound_stream->get_spectrum_absolute(chunk, now, 2048)) return false;
        const size_t lines = chunk.get_sample_count(), channels = chunk.get_channels();
        if (!lines || !channels || !chunk.get_sample_rate()) return false;
        const double hz = chunk.get_sample_rate() / 2.0 / static_cast<double>(lines);
        static constexpr double edges[] = {30, 160, 700, 2800, 11000};
        for (size_t b = 0; b < 4; ++b) {
            const size_t from = std::min(lines - 1, static_cast<size_t>(edges[b] / hz));
            const size_t to = std::min(lines, std::max(from + 1, static_cast<size_t>(edges[b + 1] / hz)));
            double loudest = 0;
            for (size_t i = from; i < to; ++i)
                for (size_t ch = 0; ch < channels; ++ch) loudest = std::max(loudest, static_cast<double>(chunk.get_data()[i * channels + ch]));
            const double db = 20.0 * std::log10(loudest + 1e-9) + static_cast<double>(b) * 6.0; // the high bands are quieter by nature
            out[b] = std::clamp(static_cast<float>((db + 54.0) / 44.0), 0.f, 1.f);
        }
        return true;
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
};

// ---- foobar2000's menus. It makes them whole, with the entries, checks and keys of all components, and each entry can run itself.

segno::menu_item item_of(const menu_tree_item::ptr& from, const service_ptr& keep = {}) {
    if (from->isSeparator()) return {};
    segno::menu_item made;
    made.words = from->name() ? segno::wide(from->name()) : L"";
    if (const size_t tab = made.words.find(L'\t'); tab != made.words.npos) made.keys = made.words.substr(tab + 1), made.words.resize(tab);
    if (made.words.empty()) made.words = L" "; // without words it would be a line
    made.checked = (from->flags() & (menu_flags::checked | menu_flags::radiochecked)) != 0;
    if (from->flags() & menu_flags::disabled) return made;
    if (from->isSubmenu()) {
        for (size_t i = 0; i < from->childCount(); ++i) {
            auto child = item_of(from->childAt(i), keep);
            if (child.words.empty() && (made.more.empty() || made.more.back().words.empty())) continue;
            made.more.push_back(std::move(child));
        }
        while (!made.more.empty() && made.more.back().words.empty()) made.more.pop_back();
    } else {
        made.run = [from, keep] { fb2k::inMainThread([from, keep] { from->execute(nullptr); }); }; // on a later turn: a command can close the panel
    }
    return made;
}

// foobar2000's sign for a menu, in the size that it has there.
std::vector<uint32_t> own_sign() {
    const int side = MulDiv(16, static_cast<int>(GetDpiForSystem()), 96);
    const HICON icon = ui_control::get()->load_main_icon(side, side);
    if (!icon) return {};
    BITMAPINFO i{.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER), .biWidth = side, .biHeight = -side, .biPlanes = 1, .biBitCount = 32}};
    void* bits = nullptr;
    std::vector<uint32_t> made;
    const HDC dc = CreateCompatibleDC(nullptr);
    if (const HBITMAP picture = CreateDIBSection(dc, &i, DIB_RGB_COLORS, &bits, nullptr, 0)) {
        const HGDIOBJ before = SelectObject(dc, picture);
        if (DrawIconEx(dc, 0, 0, icon, side, side, 0, nullptr, DI_NORMAL)) {
            GdiFlush();
            made.assign(static_cast<const uint32_t*>(bits), static_cast<const uint32_t*>(bits) + side * side);
        }
        SelectObject(dc, before);
        DeleteObject(picture);
    }
    DeleteDC(dc);
    DestroyIcon(icon);
    return made;
}

segno::foobar_menus foobar::menus() {
    static const std::pair<const wchar_t*, const GUID&> parts[] = {{L"File", mainmenu_groups::file}, {L"Edit", mainmenu_groups::edit}, {L"View", mainmenu_groups::view},
        {L"Playback", mainmenu_groups::playback}, {L"Library", mainmenu_groups::library}, {L"Help", mainmenu_groups::help}};
    segno::foobar_menus all;
    for (const auto& [words, group] : parts) {
        const auto made = mainmenu_manager_v2::get();
        made->instantiate(group);
        const auto tree = made->generate_menu(mainmenu_manager::flag_show_shortcuts);
        segno::menu_item& part = all.groups.emplace_back(segno::menu_item{.words = words});
        for (size_t i = 0; i < tree->childCount(); ++i) {
            const auto one = tree->childAt(i);
            part.more.push_back(item_of(one));
            if (one->commandGuid() == standard_commands::guid_main_open) all.open = part.more.back();
            if (one->commandGuid() == standard_commands::guid_main_preferences) all.preferences = part.more.back();
        }
    }
    all.picture = own_sign();
    return all;
}

std::optional<segno::menu_item> foobar::context_menu(const std::vector<segno::foobar_item>& items) {
    if (items.empty()) return {};
    const auto db = metadb::get();
    const auto hints = metadb_hint_list::create();
    metadb_handle_list handles;
    for (const auto& it : items) {
        if (it.path.empty()) continue;
        const auto h = db->handle_create(it.path.c_str(), 0);
        file_info_impl info;
        if (!it.title.empty()) info.meta_set("title", segno::utf8(it.title).c_str());
        if (!it.artist.empty()) info.meta_set("artist", segno::utf8(it.artist).c_str());
        if (!it.album.empty()) info.meta_set("album", segno::utf8(it.album).c_str());
        if (!it.album_artist.empty()) info.meta_set("album artist", segno::utf8(it.album_artist).c_str());
        if (it.track > 0) info.meta_set("tracknumber", std::to_string(it.track).c_str());
        if (it.disc > 0) info.meta_set("discnumber", std::to_string(it.disc).c_str());
        if (it.year > 0) info.meta_set("date", std::to_string(it.year).c_str());
        if (it.duration > 0) info.set_length(static_cast<double>(it.duration) / 1000.0);
        hints->add_hint(h, info, filestats_invalid, true);
        handles.add_item(h);
    }
    if (handles.get_count() == 0) return {};
    hints->on_done();
    contextmenu_manager_v2::ptr made;
    if (!contextmenu_manager_v2::tryGet(made)) return {};
    made->init_context(handles, contextmenu_manager::flag_show_shortcuts);
    const auto tree = made->build_menu();
    if (!tree) return {};
    segno::menu entries;
    for (size_t i = 0; i < tree->childCount(); ++i) {
        auto one = item_of(tree->childAt(i), made);
        if (one.words.empty() && (entries.empty() || entries.back().words.empty())) continue;
        entries.push_back(std::move(one));
    }
    while (!entries.empty() && entries.back().words.empty()) entries.pop_back();
    if (entries.empty()) return {};
    return segno::menu_item{.words = L"foobar2000", .more = std::move(entries), .picture = own_sign()};
}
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
        sound_stream.release();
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
