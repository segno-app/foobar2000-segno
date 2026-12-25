#include "frame_window.h"
#include "ui/album_view.h"
#include "ui/facts.h"

#include <initguid.h>

#include <oleauto.h>
#include <uiautomation.h>
#include <wrl/implements.h>

#include <atomic>
#include <iterator>
#include <mutex>
#include <thread>

#pragma comment(lib, "ole32")

using namespace segno;
using Microsoft::WRL::ClassicCom;
using Microsoft::WRL::RuntimeClass;
using Microsoft::WRL::RuntimeClassFlags;

namespace {

// Writes down what a screen reader is told: "focus Play", "changed Pause", "said Segno does not answer."
class listener : public RuntimeClass<RuntimeClassFlags<ClassicCom>, IUIAutomationFocusChangedEventHandler, IUIAutomationPropertyChangedEventHandler, IUIAutomationNotificationEventHandler> {
public:
    STDMETHODIMP HandleFocusChangedEvent(IUIAutomationElement* e) override {
        BSTR name = nullptr;
        if (e && SUCCEEDED(e->get_CurrentName(&name))) add(L"focus ", name);
        return S_OK;
    }
    STDMETHODIMP HandlePropertyChangedEvent(IUIAutomationElement*, PROPERTYID, VARIANT v) override {
        if (v.vt == VT_BSTR) add(L"changed ", SysAllocString(v.bstrVal));
        else if (v.vt == VT_I4) add(L"state ", SysAllocString(std::to_wstring(v.lVal).c_str()));
        return S_OK;
    }
    STDMETHODIMP HandleNotificationEvent(IUIAutomationElement*, NotificationKind, NotificationProcessing, BSTR words, BSTR) override {
        add(L"said ", SysAllocString(words));
        return S_OK;
    }
    bool has(const std::wstring& what) {
        const std::lock_guard lock(m_lock);
        return std::ranges::find(m_all, what) != m_all.end();
    }
    int count(const std::wstring& what) {
        const std::lock_guard lock(m_lock);
        return static_cast<int>(std::ranges::count(m_all, what));
    }
    bool has_time() { // "changed 1:20 of 4:52"
        const std::lock_guard lock(m_lock);
        return std::ranges::any_of(m_all, [](const std::wstring& one) { return one.starts_with(L"changed ") && one.find(L" of ") != std::wstring::npos; });
    }
    void print() {
        const std::lock_guard lock(m_lock);
        for (const auto& one : m_all) std::printf("  heard: %ls\n", one.c_str());
    }

private:
    void add(const wchar_t* kind, BSTR words) {
        const std::lock_guard lock(m_lock);
        m_all.push_back(kind + std::wstring(words ? words : L""));
        SysFreeString(words);
    }
    std::mutex m_lock;
    std::vector<std::wstring> m_all;
};

// This thread as an apartment, as foobar2000's main thread is one, and the other threads as another, for all of these tests: UI Automation
// keeps what it has found in them.
void enter_apartment() {
    static CO_MTA_USAGE_COOKIE others{};
    static const bool entered = SUCCEEDED(CoIncrementMTAUsage(&others)) && SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
    CHECK(entered);
}

// The frame as a screen reader sees it: from a thread of its own, while this one answers.
struct heard_window {
    const int apartment = (enter_apartment(), 0);
    frame_window w{true};
    ComPtr<IUIAutomation5> automation; // of the other thread
    ComPtr<listener> heard = Microsoft::WRL::Make<listener>();

    heard_window() {
        w.settle();
        ask([&] {
            NEED(SUCCEEDED(CoCreateInstance(CLSID_CUIAutomation8, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&automation))));
            automation->put_ConnectionTimeout(20000); // milliseconds, for a machine that is busy: after the usual 2000 there is no answer
            CHECK(SUCCEEDED(automation->AddFocusChangedEventHandler(nullptr, heard.Get())));
            PROPERTYID ids[] = {UIA_NamePropertyId, UIA_ToggleToggleStatePropertyId, UIA_ValueValuePropertyId, UIA_ExpandCollapseExpandCollapseStatePropertyId};
            CHECK(SUCCEEDED(automation->AddPropertyChangedEventHandlerNativeArray(panel().Get(), TreeScope_Subtree, nullptr, heard.Get(), ids, static_cast<int>(std::size(ids)))));
            CHECK(SUCCEEDED(automation->AddNotificationEventHandler(panel().Get(), TreeScope_Subtree, nullptr, heard.Get())));
        });
    }
    ~heard_window() {
        ask([&] { automation->RemoveAllEventHandlers(), automation.Reset(); });
    }
    // What ends the test there ends it here.
    template <class F>
    void ask(F f) {
        std::atomic<bool> done = false;
        std::exception_ptr ends;
        std::thread other([&] {
            const HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            try {
                f();
            } catch (...) {
                ends = std::current_exception();
            }
            done = true;
            if (SUCCEEDED(hr)) CoUninitialize();
        });
        while (!done) {
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 5, QS_ALLINPUT);
            w.settle();
        }
        other.join();
        if (ends) std::rethrow_exception(ends);
    }
    // Until it is so, however busy the machine is. False: it does not come.
    template <class F>
    bool comes(F so) {
        for (const auto from = GetTickCount64(); !so() && GetTickCount64() - from < 20000;) MsgWaitForMultipleObjects(0, nullptr, FALSE, 10, QS_ALLINPUT), w.settle();
        return so();
    }
    void hears(const std::wstring& what) {
        if (comes([&] { return heard->has(what); })) return;
        std::printf("  not heard: %ls\n", what.c_str());
        heard->print();
        CHECK(!"heard");
    }

    // On the other thread.
    ComPtr<IUIAutomationElement> panel() {
        ComPtr<IUIAutomationElement> e;
        NEED(SUCCEEDED(automation->ElementFromHandle(w.window, &e)) && e);
        return e;
    }
    std::vector<ComPtr<IUIAutomationElement>> all(IUIAutomationElement* in) {
        ComPtr<IUIAutomationCondition> every;
        automation->get_ControlViewCondition(&every);
        ComPtr<IUIAutomationElementArray> found;
        in->FindAll(TreeScope_Descendants, every.Get(), &found);
        std::vector<ComPtr<IUIAutomationElement>> list;
        int n = 0;
        if (found) found->get_Length(&n);
        for (int i = 0; i < n; ++i) found->GetElement(i, &list.emplace_back());
        return list;
    }
    static std::wstring name(IUIAutomationElement* e) {
        BSTR words = nullptr;
        e->get_CurrentName(&words);
        const std::wstring made = words ? words : L"";
        SysFreeString(words);
        return made;
    }
    static int kind(IUIAutomationElement* e) {
        CONTROLTYPEID id = 0;
        e->get_CurrentControlType(&id);
        return id;
    }
    ComPtr<IUIAutomationElement> find(std::wstring_view words) {
        for (const auto& e : all(panel().Get()))
            if (name(e.Get()).starts_with(words)) return e;
        std::printf("  not found: %ls\n", std::wstring(words).c_str());
        NEED(!"found");
        return {};
    }
    template <class T>
    static ComPtr<T> pattern(IUIAutomationElement* e, PATTERNID id) {
        ComPtr<T> p;
        e->GetCurrentPatternAs(id, IID_PPV_ARGS(&p));
        NEED(p);
        return p;
    }
};

} // namespace

TEST(client_tree, "FB-UI-06: UI Automation finds the parts, their buttons and the rows of their lists, with kinds, names and positions") {
    heard_window h;
    h.w.f->open(section::albums), h.w.settle();
    h.ask([&] {
        const auto all = h.all(h.panel().Get());
        CHECK(all.size() > 40);
        int edits = 0, rows = 0;
        for (const auto& e : all) {
            const int kind = h.kind(e.Get());
            CHECK(!h.name(e.Get()).empty());
            edits += kind == UIA_EditControlTypeId, rows += kind == UIA_ListItemControlTypeId;
        }
        CHECK(edits == 1 && rows == 27); // the search box, which is Windows' own, has its name too
        CHECK(h.kind(h.find(L"Search").Get()) == UIA_EditControlTypeId);
        const auto home = h.find(L"Home");
        const auto tab = h.pattern<IUIAutomationSelectionItemPattern>(home.Get(), UIA_SelectionItemPatternId);
        BOOL chosen = TRUE, off = FALSE;
        tab->get_CurrentIsSelected(&chosen);
        CHECK(!chosen && h.kind(home.Get()) == UIA_TabItemControlTypeId);
        VARIANT place;
        VariantInit(&place);
        h.find(L"Artists")->GetCurrentPropertyValue(UIA_PositionInSetPropertyId, &place);
        CHECK(place.vt == VT_I4 && place.lVal == 2);
        std::vector<ComPtr<IUIAutomationElement>> list;
        std::ranges::copy_if(all, std::back_inserter(list), [&](const auto& e) { return h.kind(e.Get()) == UIA_ListItemControlTypeId; });
        list.back()->get_CurrentIsOffscreen(&off);
        CHECK(off);
        list.front()->get_CurrentIsOffscreen(&off);
        CHECK(!off);
        ComPtr<IUIAutomationTreeWalker> walker;
        h.automation->get_ControlViewWalker(&walker);
        ComPtr<IUIAutomationElement> up, page, before, after;
        walker->GetParentElement(list[1].Get(), &up);
        walker->GetParentElement(up.Get(), &page);
        CHECK(h.kind(up.Get()) == UIA_ListControlTypeId && h.name(page.Get()) == L"Albums" && h.kind(page.Get()) == UIA_GroupControlTypeId);
        walker->GetPreviousSiblingElement(list[1].Get(), &before), walker->GetNextSiblingElement(list[1].Get(), &after);
        CHECK(h.name(before.Get()) == h.name(list[0].Get()) && h.name(after.Get()) == h.name(list[2].Get()));
    });
}

TEST(client_acts, "FB-UI-06: through UI Automation buttons are pressed, albums opened, options switched and sliders set") {
    heard_window h;
    h.w.f->open(section::albums), h.w.settle();
    h.ask([&] {
        const auto shuffle = h.pattern<IUIAutomationTogglePattern>(h.find(L"Shuffle").Get(), UIA_TogglePatternId);
        ToggleState on = ToggleState_On;
        shuffle->get_CurrentToggleState(&on);
        CHECK(on == ToggleState_Off && SUCCEEDED(shuffle->Toggle()));
        shuffle->get_CurrentToggleState(&on);
        CHECK(on == ToggleState_On);
        const auto loud = h.pattern<IUIAutomationRangeValuePattern>(h.find(L"Volume").Get(), UIA_RangeValuePatternId);
        double value = 0;
        CHECK(SUCCEEDED(loud->SetValue(30)) && SUCCEEDED(loud->get_CurrentValue(&value)) && value == 30 && FAILED(loud->SetValue(101)));
        ComPtr<IUIAutomationElement> cover, old;
        for (const auto& e : h.all(h.panel().Get()))
            if (h.kind(e.Get()) == UIA_ListItemControlTypeId && !cover) cover = e;
        const std::wstring album = h.name(cover.Get());
        old = cover;
        CHECK(SUCCEEDED(h.pattern<IUIAutomationInvokePattern>(cover.Get(), UIA_InvokePatternId)->Invoke()));
        const auto page = h.find(album.substr(0, album.find(L", ")));
        CHECK(h.kind(page.Get()) == UIA_GroupControlTypeId);
        BSTR gone = nullptr;
        CHECK(old->get_CurrentName(&gone) == static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE)); // its page is not in front
        SysFreeString(gone);
        const auto details = h.pattern<IUIAutomationExpandCollapsePattern>(h.find(L"Details").Get(), UIA_ExpandCollapsePatternId);
        ExpandCollapseState open = ExpandCollapseState_Collapsed;
        CHECK(SUCCEEDED(details->Expand()) && SUCCEEDED(details->get_CurrentExpandCollapseState(&open)) && open == ExpandCollapseState_Expanded);
        CHECK(SUCCEEDED(details->Collapse()) && SUCCEEDED(details->get_CurrentExpandCollapseState(&open)) && open == ExpandCollapseState_Collapsed);
    });
    CHECK(h.w.segno.count("shuffle") == 1);
}

TEST(client_hears, "FB-UI-06: what has the keyboard is told when it changes, its state too, a slider's value only after a key, and news at once") {
    heard_window h;
    SetFocus(h.w.window);
    h.w.f->open(section::albums), h.w.settle();
    h.w.key(VK_TAB), h.w.key(VK_TAB);
    const auto on = [&](std::wstring_view name) { // the Tab key's way to this one
        for (int i = 0; i < 40; ++i) {
            const part* const has = h.w.f->with_keyboard();
            if (has && has->told(has->focused()).name.starts_with(name)) return;
            h.w.key(VK_TAB);
        }
        CHECK(!"reached");
    };
    on(L"Queues");
    h.hears(L"focus Queues");
    on(L"Shuffle");
    h.w.key(VK_SPACE);
    h.hears(L"state 1");
    on(L"Pause");
    h.w.key(VK_SPACE);
    h.hears(L"changed Play");
    h.w.key(VK_SPACE);
    on(L"Seek");
    h.hears(L"focus Seek");
    for (int i = 0; i < 40; ++i) h.w.segno.pass(0.1), h.w.settle();
    for (int i = 0; i < 40; ++i) MsgWaitForMultipleObjects(0, nullptr, FALSE, 10, QS_ALLINPUT), h.w.settle(); // the song goes on meanwhile
    CHECK(!h.heard->has_time());
    h.w.key(VK_RIGHT);
    CHECK(h.comes([&] { return h.heard->has_time(); }));
    h.w.segno.said = L"Added to the queue", h.w.segno.tell(change::notice);
    h.hears(L"said Added to the queue");
    h.w.key('S', {VK_CONTROL});
    h.ask([&] { // the field says what is asked
        CHECK(std::ranges::any_of(h.all(h.panel().Get()), [&](const auto& e) { return h.kind(e.Get()) == UIA_EditControlTypeId && h.name(e.Get()).starts_with(L"Save queue as playlist, "); }));
    });
}

TEST(client_outlives, "FB-UI-06: what a screen reader still holds of a panel that has gone says so") {
    heard_window h;
    ComPtr<IUIAutomationElement> kept;
    h.ask([&] { kept = h.find(L"Shuffle"); });
    h.w.content.reset();
    h.ask([&] {
        BSTR name = nullptr;
        CHECK(kept->get_CurrentName(&name) == static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE)); // and not a fault that COM has caught
        SysFreeString(name);
        kept.Reset();
    });
}
TEST(client_keeps, "FB-UI-06: what a screen reader still holds does nothing once another song, device, album or button stands there") {
    heard_window h;
    auto& segno = h.w.segno;
    ComPtr<IUIAutomationElement> kept;
    const auto keep = [&](std::wstring_view name, int kind) {
        h.ask([&] {
            kept.Reset();
            for (const auto& e : h.all(h.panel().Get()))
                if (h.kind(e.Get()) == kind && h.name(e.Get()).starts_with(name)) kept = e;
            CHECK(kept);
        });
    };
    const auto gone = [&](auto act) { h.ask([&] { CHECK(act() == static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE)); }); };
    ComPtr<IUIAutomationInvokePattern> invoke;
    ComPtr<IUIAutomationTogglePattern> toggle;
    ComPtr<IUIAutomationRangeValuePattern> value;

    h.w.f->show_queue(true), h.w.settle();
    keep(segno.now.entries[5].song->title, UIA_ListItemControlTypeId);
    h.ask([&] { invoke = h.pattern<IUIAutomationInvokePattern>(kept.Get(), UIA_InvokePatternId); });
    segno.remove({2}), h.w.settle();
    gone([&] { return invoke->Invoke(); });

    keep(L"Shuffle", UIA_ButtonControlTypeId);
    h.ask([&] { toggle = h.pattern<IUIAutomationTogglePattern>(kept.Get(), UIA_TogglePatternId); });
    segno.play_dj("liked"), h.w.settle();
    gone([&] { return toggle->Toggle(); });

    h.w.f->show_now_playing(true), h.w.settle();
    const auto rated = [&] {
        const part& page = *h.w.f->parts()[0];
        for (int i = 0; i < page.stops(); ++i)
            if (const spoken s = page.told(i); s.name == L"Album rating") return s.id.substr(s.id.find(' ') + 1); // the page has put something before it
        return std::string();
    };
    const std::string album = segno.now.now->album_id;
    CHECK(h.comes([&] { return rated() == album; })); // until its colours are there the stars are the last album's
    keep(L"Album rating", UIA_SliderControlTypeId);
    h.ask([&] { value = h.pattern<IUIAutomationRangeValuePattern>(kept.Get(), UIA_RangeValuePatternId); });
    segno.start(segno.all[0].id == album ? 1 : 0, 1, 0, true), segno.tell(change::live), h.w.settle();
    CHECK(segno.now.now->album_id != album);
    CHECK(h.comes([&] { return rated() != album; }));
    h.ask([&] { CHECK(FAILED(value->SetValue(1))); }); // UI Automation has a word of its own for it
    h.w.f->show_now_playing(false), h.w.settle();

    const auto open = [&](std::wstring_view name) {
        keep(name, UIA_ButtonControlTypeId);
        h.ask([&] { h.pattern<IUIAutomationInvokePattern>(kept.Get(), UIA_InvokePatternId)->Invoke(); });
    };
    open(L"Play on");
    CHECK(segno.now.devices.size() > 2);
    keep(segno.now.devices[1].name, UIA_ListItemControlTypeId);
    h.ask([&] { invoke = h.pattern<IUIAutomationInvokePattern>(kept.Get(), UIA_InvokePatternId); });
    segno.now.devices.erase(segno.now.devices.begin() + 1), segno.tell(change::live), h.w.settle();
    gone([&] { return invoke->Invoke(); });
    keep(segno.now.devices[1].name, UIA_ListItemControlTypeId); // and from one flyout to the next
    h.ask([&] { invoke = h.pattern<IUIAutomationInvokePattern>(kept.Get(), UIA_InvokePatternId); });
    h.w.key(VK_ESCAPE);
    open(L"Queues");
    keep(L"Sunday walk", UIA_ListItemControlTypeId);
    gone([&] { return invoke->Invoke(); });
    for (const char* what : {"jump", "shuffle", "dislike", "rate", "on ", "go on"}) CHECK(segno.count(what) == 0);
    h.ask([&] { kept.Reset(), invoke.Reset(), toggle.Reset(), value.Reset(); });
}

TEST(client_hears_anew, "FB-UI-06: a row with the keyboard that becomes another song is told anew, and the same notice is said each time, but only then") {
    heard_window h;
    auto& segno = h.w.segno;
    SetFocus(h.w.window);
    h.w.f->show_queue(true), h.w.settle();
    const auto parts = h.w.f->parts();
    part* const queue = *std::ranges::find(parts, std::wstring(L"Queue"), &part::name);
    h.w.f->go_to(*queue, 0, 5), h.w.settle();
    const int row = queue->told(0).row;
    const auto words = [&] { return L"focus " + aloud(queue->told(0, row).name); };
    const std::wstring was = words();
    h.hears(was);
    segno.remove({static_cast<size_t>(4)}), h.w.settle(); // the heading of its album is a row too: this is the song with the keyboard
    CHECK(queue->told(0).row == row && words() != was);
    h.hears(words());

    // How often it has been said. A client in the panel's own process can get an event twice, so only more or no more counts.
    const auto heard = [&] {
        for (int i = 0; i < 40; ++i) MsgWaitForMultipleObjects(0, nullptr, FALSE, 10, QS_ALLINPUT), h.w.settle();
        return h.heard->count(L"said Added to the queue");
    };
    const auto notice = [&] { segno.said = L"Added to the queue", segno.tell(change::notice), h.w.settle(); };
    notice();
    const int once = heard();
    h.w.f->tools().ask({.title = L"Delete playlist", .button = L"Delete", .run = [](std::wstring, service::life, told) {}}), h.w.settle();
    h.w.key(VK_ESCAPE);
    CHECK(once > 0 && heard() == once);
    notice();
    CHECK(heard() > once);
}TEST(client_menu, "FB-UI-05, FB-UI-06: UI Automation finds an open menu with names, keys, checks and the menus at its side, gives it the focus, and chooses") {
    heard_window h;
    SetFocus(h.w.window);
    const DWORD thread = GetWindowThreadProcessId(h.w.window, nullptr);
    h.ask([&] {
        const auto open = [&](const wchar_t* called) { // the menu's own window
            struct wanted {
                std::wstring_view called;
                HWND found;
            } w{called, nullptr};
            for (int i = 0; i < 400 && !w.found; ++i, Sleep(5))
                EnumThreadWindows(thread, [](HWND one, LPARAM lp) {
                    auto& to = *reinterpret_cast<wanted*>(lp);
                    wchar_t kind[40]{}, name[40]{};
                    GetClassNameW(one, kind, 40), InternalGetWindowText(one, name, 40);
                    if (std::wstring_view(kind) == L"foo_segno_menu" && name == to.called && IsWindowVisible(one)) to.found = one;
                    return TRUE;
                }, reinterpret_cast<LPARAM>(&w));
            ComPtr<IUIAutomationElement> e;
            NEED(w.found && SUCCEEDED(h.automation->ElementFromHandle(w.found, &e)) && e);
            CHECK(h.kind(e.Get()) == UIA_MenuControlTypeId && h.name(e.Get()) == called);
            return e;
        };
        const auto entries = [&](const ComPtr<IUIAutomationElement>& in) {
            std::wstring words;
            for (const auto& e : h.all(in.Get())) CHECK(h.kind(e.Get()) == UIA_MenuItemControlTypeId), words += h.name(e.Get()) + L"; ";
            return words;
        };
        CHECK(SUCCEEDED(h.pattern<IUIAutomationInvokePattern>(h.find(L"Menu").Get(), UIA_InvokePatternId)->Invoke()));
        const auto menu = open(L"Menu");
        CHECK(entries(menu) == L"Open file…; Preferences…; Sign out, Ann; foobar2000; ");
        const auto entry_of = [&](const wchar_t* called, size_t n) {
            const auto all = h.all(open(called).Get());
            NEED(n < all.size());
            return all[n];
        };
        const auto rows = h.all(menu.Get());
        NEED(rows.size() == 4);
        BSTR keys = nullptr;
        CHECK(SUCCEEDED(rows[0]->get_CurrentAcceleratorKey(&keys)) && std::wstring_view(keys ? keys : L"") == L"Ctrl+O");
        SysFreeString(keys);
        BOOL has = FALSE;
        CHECK(SUCCEEDED(rows[1]->SetFocus()) && SUCCEEDED(rows[1]->get_CurrentHasKeyboardFocus(&has)) && has);

        const auto more = h.pattern<IUIAutomationExpandCollapsePattern>(rows[3].Get(), UIA_ExpandCollapsePatternId);
        ExpandCollapseState state = ExpandCollapseState_Expanded;
        CHECK(SUCCEEDED(more->get_CurrentExpandCollapseState(&state)) && state == ExpandCollapseState_Collapsed && SUCCEEDED(more->Expand()));
        CHECK(SUCCEEDED(more->get_CurrentExpandCollapseState(&state)) && state == ExpandCollapseState_Expanded);
        const auto groups = open(L"foobar2000");
        CHECK(entries(groups) == L"File; Edit; Playback; ");
        CHECK(SUCCEEDED(h.pattern<IUIAutomationExpandCollapsePattern>(entry_of(L"foobar2000", 2).Get(), UIA_ExpandCollapsePatternId)->Expand()));
        CHECK(SUCCEEDED(h.pattern<IUIAutomationExpandCollapsePattern>(entry_of(L"Playback", 0).Get(), UIA_ExpandCollapsePatternId)->Expand()));
        ToggleState on = ToggleState_Off;
        CHECK(SUCCEEDED(h.pattern<IUIAutomationTogglePattern>(entry_of(L"Order", 0).Get(), UIA_TogglePatternId)->get_CurrentToggleState(&on)) && on == ToggleState_On);
        CHECK(SUCCEEDED(h.pattern<IUIAutomationInvokePattern>(rows[2].Get(), UIA_InvokePatternId)->Invoke()));
        for (int i = 0; i < 400 && !h.w.segno.count("ask to sign out"); ++i) Sleep(5);
        BSTR name = nullptr;
        CHECK(rows[0]->get_CurrentName(&name) == static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE));
        SysFreeString(name);
    });
    CHECK(h.w.segno.count("ask to sign out") == 1);
    h.hears(L"focus Preferences…");
}
