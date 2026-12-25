#include "window/automation.h"

#include "ui/facts.h"

#include <initguid.h>

#include <oleauto.h>
#include <uiautomation.h>
#include <wrl/implements.h>

#include <algorithm>
#include <cmath>

#pragma comment(lib, "uiautomationcore")
#pragma comment(lib, "oleaut32")

namespace segno {

struct automation::panel {
    HWND window;
    root* shown; // null once the panel has gone
    std::function<void(const std::function<void()>&)> act;
    kind is;
    std::wstring name;
};

namespace {

using role = spoken::role;
using place = automation::place;
using panel_ptr = std::shared_ptr<automation::panel>;

part* part_of(const automation::panel& p, int number) {
    const auto all = p.shown->parts();
    const auto it = std::ranges::find(all, number, &part::number);
    return it == all.end() ? nullptr : *it;
}

// With what stands there now.
place place_of(const part& of, int stop = -1, int row = -1) { return {of.number(), stop, row, stop < 0 ? "" : of.told(stop, row).id}; }

// Nothing: the keyboard is elsewhere, in a text field, or on none of the stops.
std::optional<place> with_keyboard(const automation::panel& p) {
    part* const of = p.shown->with_keyboard();
    if (!of) return {};
    const int stop = of->focused();
    const spoken s = of->told(stop);
    if (!s.is_told()) return {};
    return place_of(*of, stop, s.is == role::list && s.row < s.rows ? s.row : -1);
}

BSTR text(const std::wstring& words) {
    const std::wstring made = aloud(words);
    return SysAllocStringLen(made.data(), static_cast<UINT>(made.size()));
}

ToggleState toggled(const spoken& s) { return s.chosen.value_or(false) ? ToggleState_On : ToggleState_Off; }
ExpandCollapseState folded(const spoken& s) { return s.chosen.value_or(false) ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed; }

using Microsoft::WRL::ClassicCom;
using Microsoft::WRL::RuntimeClass;
using Microsoft::WRL::RuntimeClassFlags;

// One thing in the tree: the panel, a part, a stop or a row.
class element final : public RuntimeClass<RuntimeClassFlags<ClassicCom>, IRawElementProviderSimple, IRawElementProviderFragment, IRawElementProviderFragmentRoot,
                          IInvokeProvider, IToggleProvider, IExpandCollapseProvider, ISelectionItemProvider, IRangeValueProvider, IValueProvider> {
public:
    element(panel_ptr p, place at) : m_panel(std::move(p)), m_place(at) {}

    // Only the whole panel is a root.
    STDMETHODIMP QueryInterface(REFIID id, void** out) override {
        if (id == __uuidof(IRawElementProviderFragmentRoot) && !is_panel()) return *out = nullptr, E_NOINTERFACE;
        return RuntimeClass::QueryInterface(id, out);
    }

    // ---- What it is
    STDMETHODIMP get_ProviderOptions(ProviderOptions* out) override {
        *out = static_cast<ProviderOptions>(ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading);
        return S_OK;
    }
    STDMETHODIMP get_HostRawElementProvider(IRawElementProviderSimple** out) override {
        *out = nullptr;
        return is_panel() ? UiaHostProviderFromHwnd(m_panel->window, out) : S_OK;
    }
    STDMETHODIMP GetPatternProvider(PATTERNID id, IUnknown** out) override {
        *out = nullptr;
        return look([&](part*, const spoken& s) {
            const bool has = id == UIA_InvokePatternId ? s.is == role::button || s.is == role::link || s.is == role::row || s.is == role::item
                : id == UIA_TogglePatternId           ? s.is == role::toggle || (s.is == role::item && s.chosen)
                : id == UIA_ExpandCollapsePatternId   ? s.is == role::fold || s.is == role::submenu
                : id == UIA_SelectionItemPatternId    ? s.chosen && (s.is == role::tab || s.is == role::row)
                                                      : s.is == role::slider && (id == UIA_RangeValuePatternId || id == UIA_ValuePatternId);
            if (has) AddRef(), *out = static_cast<IRawElementProviderSimple*>(this);
            return S_OK;
        });
    }
    STDMETHODIMP GetPropertyValue(PROPERTYID id, VARIANT* out) override {
        VariantInit(out);
        const auto number = [&](int n) { out->vt = VT_I4, out->lVal = n; };
        const auto yes = [&](bool on) { out->vt = VT_BOOL, out->boolVal = on ? VARIANT_TRUE : VARIANT_FALSE; };
        const auto words = [&](const std::wstring& w) { if (!w.empty()) out->vt = VT_BSTR, out->bstrVal = text(w); };
        return look([&](part* of, const spoken& s) {
            const bool thing = m_place.stop >= 0;
            switch (id) {
            case UIA_NamePropertyId: words(thing ? s.name : of ? of->name() : m_panel->name); break;
            case UIA_ControlTypePropertyId: number(kind(s)); break;
            case UIA_AcceleratorKeyPropertyId: words(s.keys); break;
            case UIA_IsEnabledPropertyId: yes(s.on); break;
            case UIA_IsKeyboardFocusablePropertyId: yes(thing); break;
            case UIA_HasKeyboardFocusPropertyId: yes(with_keyboard(*m_panel) == m_place); break;
            case UIA_IsOffscreenPropertyId: if (thing) yes(width(s.at) <= 0); break;
            // A part without a name is not worth a word: what is in it stands in the panel.
            case UIA_IsControlElementPropertyId:
            case UIA_IsContentElementPropertyId: yes(thing || !of || !of->name().empty()); break;
            case UIA_PositionInSetPropertyId: if (s.of) number(s.place); break;
            case UIA_SizeOfSetPropertyId: if (s.of) number(s.of); break;
            default: break;
            }
            return S_OK;
        });
    }
    STDMETHODIMP get_BoundingRectangle(UiaRect* out) override {
        *out = {};
        return look([&](part* of, const spoken& s) {
            const rect r = m_place.stop >= 0 ? s.at : of ? of->area() : rect{};
            const double scale = GetDpiForWindow(m_panel->window) / 96.0;
            POINT corner{};
            ClientToScreen(m_panel->window, &corner);
            if (width(r) > 0) *out = {corner.x + r.left * scale, corner.y + r.top * scale, width(r) * scale, height(r) * scale};
            return S_OK;
        });
    }

    // ---- Where it is in the tree
    STDMETHODIMP GetRuntimeId(SAFEARRAY** out) override {
        *out = nullptr;
        if (is_panel()) return S_OK; // the window's own
        const auto what = std::hash<std::string>{}(m_place.id);
        const int id[] = {UiaAppendRuntimeId, m_place.part, m_place.stop, m_place.row, static_cast<int>(what >> 32), static_cast<int>(what)};
        *out = SafeArrayCreateVector(VT_I4, 0, static_cast<ULONG>(std::size(id)));
        if (!*out) return E_OUTOFMEMORY;
        for (LONG i = 0; i < static_cast<LONG>(std::size(id)); ++i) SafeArrayPutElement(*out, &i, const_cast<int*>(&id[i]));
        return S_OK;
    }
    STDMETHODIMP GetEmbeddedFragmentRoots(SAFEARRAY** out) override { return *out = nullptr, S_OK; }
    STDMETHODIMP get_FragmentRoot(IRawElementProviderFragmentRoot** out) override { return *out = Microsoft::WRL::Make<element>(m_panel, place{}).Detach(), S_OK; }
    STDMETHODIMP Navigate(NavigateDirection to, IRawElementProviderFragment** out) override {
        *out = nullptr;
        return look([&](part* of, const spoken&) {
            std::optional<place> next;
            if (to == NavigateDirection_FirstChild) next = child(m_place, of, 0, 1);
            else if (to == NavigateDirection_LastChild) next = child(m_place, of, count(m_place, of) - 1, -1);
            else if (!is_panel()) {
                const place up = m_place.row >= 0 ? place_of(*of, m_place.stop) : m_place.stop >= 0 ? place_of(*of) : place{};
                const int by = to == NavigateDirection_NextSibling ? 1 : -1;
                next = to == NavigateDirection_Parent ? up : child(up, up.part ? of : nullptr, index() + by, by);
            }
            if (next) *out = made(*next);
            return S_OK;
        });
    }
    STDMETHODIMP ElementProviderFromPoint(double x, double y, IRawElementProviderFragment** out) override {
        *out = nullptr;
        return look([&](part*, const spoken&) {
            POINT p{std::lround(x), std::lround(y)};
            ScreenToClient(m_panel->window, &p);
            const float scale = static_cast<float>(GetDpiForWindow(m_panel->window)) / 96;
            const auto found = m_panel->shown->told_at({static_cast<float>(p.x) / scale, static_cast<float>(p.y) / scale});
            if (found.of) *out = made(place_of(*found.of, found.stop, found.row));
            return S_OK;
        });
    }
    STDMETHODIMP GetFocus(IRawElementProviderFragment** out) override {
        *out = nullptr;
        return look([&](part*, const spoken&) {
            if (const auto has = with_keyboard(*m_panel)) *out = made(*has);
            return S_OK;
        });
    }

    // ---- What can be done with it
    STDMETHODIMP SetFocus() override {
        return act([&](part* of, const spoken&) {
            if (m_panel->is == automation::kind::panel) ::SetFocus(m_panel->window); // a menu never takes it from its owner
            if (of && m_place.stop >= 0) m_panel->shown->go_to(*of, m_place.stop, m_place.row);
            return S_OK;
        });
    }
    STDMETHODIMP Invoke() override { return use(); }
    STDMETHODIMP Toggle() override { return use(); }
    STDMETHODIMP get_ToggleState(ToggleState* out) override {
        return look([&](part*, const spoken& s) { return *out = toggled(s), S_OK; });
    }
    STDMETHODIMP Expand() override { return fold(true); }
    STDMETHODIMP Collapse() override { return fold(false); }
    STDMETHODIMP get_ExpandCollapseState(ExpandCollapseState* out) override {
        return look([&](part*, const spoken& s) { return *out = folded(s), S_OK; });
    }
    STDMETHODIMP Select() override { return m_place.row < 0 ? use() : SetFocus(); }
    STDMETHODIMP AddToSelection() override { return UIA_E_INVALIDOPERATION; }
    STDMETHODIMP RemoveFromSelection() override { return UIA_E_INVALIDOPERATION; }
    STDMETHODIMP get_IsSelected(BOOL* out) override {
        return look([&](part*, const spoken& s) { return *out = s.chosen.value_or(false), S_OK; });
    }
    STDMETHODIMP get_SelectionContainer(IRawElementProviderSimple** out) override { return *out = nullptr, S_OK; }
    STDMETHODIMP SetValue(double to) override {
        return act([&](part* of, const spoken& s) {
            if (!(to >= s.least && to <= s.most)) return E_INVALIDARG;
            of->set(m_place.stop, to);
            return S_OK;
        });
    }
    STDMETHODIMP get_Value(double* out) override { return number(out, &spoken::now); }
    STDMETHODIMP get_Minimum(double* out) override { return number(out, &spoken::least); }
    STDMETHODIMP get_Maximum(double* out) override { return number(out, &spoken::most); }
    STDMETHODIMP get_SmallChange(double* out) override { return number(out, &spoken::step); }
    STDMETHODIMP get_LargeChange(double* out) override { return number(out, &spoken::step); }
    // A slider's value in words can be read, not written.
    STDMETHODIMP SetValue(LPCWSTR) override { return UIA_E_INVALIDOPERATION; }
    STDMETHODIMP get_Value(BSTR* out) override {
        *out = nullptr;
        return look([&](part*, const spoken& s) { return *out = text(s.value), S_OK; });
    }
    STDMETHODIMP get_IsReadOnly(BOOL* out) override {
        return look([&](part*, const spoken&) { return *out = FALSE, S_OK; });
    }

private:
    bool is_panel() const { return !m_place.part; }

    // Around everything: f gets what this stands for now. An exception does not leave a COM call.
    template <class F>
    HRESULT look(F f) const {
        try {
            if (!m_panel->shown) return UIA_E_ELEMENTNOTAVAILABLE;
            part* const of = is_panel() ? nullptr : part_of(*m_panel, m_place.part);
            if (!is_panel() && (!of || m_place.stop >= of->stops())) return UIA_E_ELEMENTNOTAVAILABLE;
            spoken s;
            if (m_place.stop >= 0) {
                s = of->told(m_place.stop);
                if (!s.is_told() || m_place.row >= s.rows) return UIA_E_ELEMENTNOTAVAILABLE;
                if (m_place.row >= 0) s = of->told(m_place.stop, m_place.row);
                if (s.id != m_place.id) return UIA_E_ELEMENTNOTAVAILABLE; // it was made for another one
            }
            return f(of, s);
        } catch (const std::exception&) {
            return E_FAIL;
        }
    }
    // As a message of the window does it: time goes on first, and can take away what this stands for, so it is looked up after that.
    template <class F>
    HRESULT act(F f) const {
        return look([&](part*, const spoken&) {
            HRESULT done = S_OK;
            m_panel->act([&] { done = look(f); });
            return done;
        });
    }
    HRESULT use() {
        return act([&](part* of, const spoken& s) -> HRESULT {
            if (!s.on) return UIA_E_ELEMENTNOTENABLED;
            m_panel->shown->use(*of, m_place.stop, m_place.row);
            return S_OK;
        });
    }
    HRESULT fold(bool open) {
        BOOL is = FALSE;
        const HRESULT hr = get_IsSelected(&is);
        return FAILED(hr) || (is != FALSE) == open ? hr : use();
    }
    HRESULT number(double* out, double spoken::*which) const {
        return look([&](part*, const spoken& s) { return *out = s.*which, S_OK; });
    }
    IRawElementProviderFragment* made(place at) const { return Microsoft::WRL::Make<element>(m_panel, at).Detach(); }

    int kind(const spoken& s) const {
        switch (s.is) {
        case role::button:
        case role::toggle:
        case role::fold: return UIA_ButtonControlTypeId;
        case role::tab: return UIA_TabItemControlTypeId;
        case role::link: return UIA_HyperlinkControlTypeId;
        case role::slider: return UIA_SliderControlTypeId;
        case role::list: return UIA_ListControlTypeId;
        case role::row: return UIA_ListItemControlTypeId;
        case role::item:
        case role::submenu: return UIA_MenuItemControlTypeId;
        default: return !is_panel() ? UIA_GroupControlTypeId : m_panel->is == automation::kind::menu ? UIA_MenuControlTypeId : UIA_PaneControlTypeId;
        }
    }
    // What is in it, by numbers: the panel's parts, a part's stops, a list's rows. Which one this is in what it is in.
    int count(place in, part* of) const {
        if (!in.part) return static_cast<int>(m_panel->shown->parts().size());
        return in.row >= 0 ? 0 : in.stop < 0 ? of->stops() : of->told(in.stop).rows;
    }
    int index() const {
        if (m_place.row >= 0) return m_place.row;
        if (m_place.stop >= 0) return m_place.stop;
        const auto all = m_panel->shown->parts();
        return static_cast<int>(std::ranges::find(all, m_place.part, &part::number) - all.begin());
    }
    // From this one on, over the text fields.
    std::optional<place> child(place in, part* of, int i, int by) const {
        for (const int n = count(in, of); i >= 0 && i < n; i += by) {
            if (!in.part) return place_of(*m_panel->shown->parts()[static_cast<size_t>(i)]);
            if (in.stop >= 0) return place_of(*of, in.stop, i);
            if (of->told(i).is_told()) return place_of(*of, i);
        }
        return {};
    }

    const panel_ptr m_panel;
    const place m_place;
};

ComPtr<IRawElementProviderSimple> element_at(const panel_ptr& p, place at) { return Microsoft::WRL::Make<element>(p, at); }

struct variant : VARIANT {
    variant() { VariantInit(this); }
    explicit variant(const std::wstring& w) : variant() { vt = VT_BSTR, bstrVal = text(w); }
    explicit variant(int n) : variant() { vt = VT_I4, lVal = n; }
    explicit variant(bool on) : variant() { vt = VT_BOOL, boolVal = on ? VARIANT_TRUE : VARIANT_FALSE; }
    ~variant() { VariantClear(this); }
    variant(const variant&) = delete;
    variant& operator=(const variant&) = delete;
};

} // namespace

automation::automation(HWND window, root& shown, std::function<void(const std::function<void()>&)> act, kind is, std::wstring name)
    : m_panel(std::make_shared<panel>(window, &shown, std::move(act), is, std::move(name))) {}

automation::~automation() {
    if (m_panel->is == kind::menu && UiaClientsAreListening()) UiaRaiseAutomationEvent(element_at(m_panel, {}).Get(), UIA_MenuClosedEventId);
    m_panel->shown = nullptr;
    UiaReturnRawElementProvider(m_panel->window, 0, 0, nullptr); // it forgets this window
}

std::optional<LRESULT> automation::asked(WPARAM wp, LPARAM lp) const {
    if (static_cast<long>(lp) != UiaRootObjectId) return {};
    return UiaReturnRawElementProvider(m_panel->window, wp, lp, element_at(m_panel, {}).Get());
}

void automation::opened() {
    if (UiaClientsAreListening()) UiaRaiseAutomationEvent(element_at(m_panel, {}).Get(), UIA_MenuOpenedEventId);
}

void automation::follow(bool key) {
    if (!UiaClientsAreListening()) return;
    m_key |= key;

    auto all = m_panel->shown->said();
    std::erase_if(all, [](const said_words& s) { return s.words.empty(); });
    const auto before = std::exchange(m_said, all); // first: telling can bring in another message
    for (const auto& one : all)
        if (std::ranges::find(before, one) == before.end()) {
            const variant what(one.words), which(std::wstring(L"news"));
            UiaRaiseNotificationEvent(element_at(m_panel, {}).Get(), NotificationKind_Other, NotificationProcessing_All, what.bstrVal, which.bstrVal);
        }

    const auto has = with_keyboard(*m_panel);
    const place now = has.value_or(place{});
    const part* const of = has ? part_of(*m_panel, now.part) : nullptr;
    const spoken says = of ? of->told(now.stop, now.row) : spoken{};
    const spoken was = std::exchange(m_told, says);
    if (std::exchange(m_place, now) != now) {
        m_key = false;
        if (has) UiaRaiseAutomationEvent(element_at(m_panel, now).Get(), UIA_AutomationFocusChangedEventId);
        return;
    }
    if (!has) return;
    const auto one = element_at(m_panel, now);
    const auto changed = [&](PROPERTYID id, const variant& a, const variant& b) { UiaRaiseAutomationPropertyChangedEvent(one.Get(), id, a, b); };
    if (says.name != was.name) changed(UIA_NamePropertyId, variant(was.name), variant(says.name));
    if (says.chosen != was.chosen && says.chosen && was.chosen) {
        if (says.is == role::toggle) changed(UIA_ToggleToggleStatePropertyId, variant(toggled(was)), variant(toggled(says)));
        else if (says.is == role::fold || says.is == role::submenu) changed(UIA_ExpandCollapseExpandCollapseStatePropertyId, variant(folded(was)), variant(folded(says)));
        else changed(UIA_SelectionItemIsSelectedPropertyId, variant(*was.chosen), variant(*says.chosen));
    }
    if (says.value != was.value && std::exchange(m_key, false)) changed(UIA_ValueValuePropertyId, variant(was.value), variant(says.value));
}

} // namespace segno