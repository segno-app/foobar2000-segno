#include "ui/text_field.h"

#include "look/measures.h"
#include "ui/facts.h"
#include "ui/keys.h"

#include <initguid.h>

#include <commctrl.h>
#include <oleacc.h>

#include <cmath>

#pragma comment(lib, "comctl32")

namespace segno {

using namespace measure;

constexpr WPARAM ctrl_f = 6, ctrl_backspace = 0x7F; // as letters

void text_field::open(const std::wstring& what) {
    if (m_edit || !m_tools.window) return;
    const auto instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(m_tools.window, GWLP_HINSTANCE));
    const DWORD style = WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | (m_secret ? ES_PASSWORD : 0);
    m_edit = CreateWindowExW(0, L"EDIT", L"", style, 0, 0, 0, 0, m_tools.window, nullptr, instance, nullptr);
    if (!m_edit) return;
    const std::wstring name = aloud(joined({what, m_name}));
    name_window(&name);
    if (m_secret) SendMessageW(m_edit, EM_SETPASSWORDCHAR, 0x25CF, 0);
    SetWindowSubclass(m_edit, procedure, 0, reinterpret_cast<DWORD_PTR>(this));
    m_place = {};
    m_height = 0;
    text(std::exchange(m_text, {}));
    take();
}

void text_field::close() {
    if (m_edit) {
        if (!m_secret) m_text = text();
        else m_text.clear();
        if (here()) SetFocus(m_tools.window);
        RemoveWindowSubclass(m_edit, procedure, 0);
        name_window(nullptr);
        DestroyWindow(std::exchange(m_edit, nullptr));
    }
    if (m_font) DeleteObject(std::exchange(m_font, nullptr));
    if (m_brush) DeleteObject(std::exchange(m_brush, nullptr));
}

// Without COM, as in most tests, it has no name.
void text_field::name_window(const std::wstring* name) const {
    ComPtr<IAccPropServices> names;
    if (FAILED(CoCreateInstance(CLSID_AccPropServices, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&names)))) return;
    if (name) names->SetHwndPropStr(m_edit, static_cast<DWORD>(OBJID_CLIENT), CHILDID_SELF, PROPID_ACC_NAME, name->c_str());
    else names->ClearHwndProps(m_edit, static_cast<DWORD>(OBJID_CLIENT), CHILDID_SELF, &PROPID_ACC_NAME, 1);
}

std::wstring text_field::text() const {
    if (!m_edit) return m_text;
    std::wstring t(static_cast<size_t>(GetWindowTextLengthW(m_edit)), L'\0');
    if (!t.empty()) t.resize(static_cast<size_t>(GetWindowTextW(m_edit, t.data(), static_cast<int>(t.size()) + 1)));
    return t;
}

void text_field::text(const std::wstring& t) {
    if (!m_edit) {
        m_text = t;
        return;
    }
    SetWindowTextW(m_edit, t.c_str());
}

void text_field::select_all() {
    if (m_edit) SendMessageW(m_edit, EM_SETSEL, 0, -1);
}

void text_field::lock(bool on) {
    if (m_edit) SendMessageW(m_edit, EM_SETREADONLY, on, 0);
}

void text_field::show(const rect& area, float scrolled, std::optional<rect> clip) {
    place(area);
    if (!m_edit) return;
    const bool shown = (GetWindowLongW(m_edit, GWL_STYLE) & WS_VISIBLE) != 0;
    if (width(area) <= 0 || (clip && (area.top - scrolled < clip->top || area.bottom - scrolled > clip->bottom))) {
        if (shown) ShowWindow(m_edit, SW_HIDE);
        return;
    }
    if (!shown) ShowWindow(m_edit, SW_SHOWNOACTIVATE);
    const float scale = static_cast<float>(GetDpiForWindow(m_tools.window)) / 96;
    const auto pixels = [scale](float v) { return static_cast<LONG>(std::lround(v * scale)); };
    if (const int high = pixels(14); high != m_height) {
        const HFONT next = CreateFontW(-high, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        SendMessageW(m_edit, WM_SETFONT, reinterpret_cast<WPARAM>(next), TRUE);
        SendMessageW(m_edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0); // a new font brings its own
        if (m_font) DeleteObject(m_font);
        m_font = next;
        m_height = high;
    }
    const float middle = centre(area).y - scrolled;
    const RECT to{pixels(area.left + (m_letters_from > 0 ? m_letters_from : field_side)), pixels(middle - 10), pixels(area.right - field_side), pixels(middle + 10)};
    if (EqualRect(&to, &m_place)) return;
    m_place = to;
    SetWindowPos(m_edit, nullptr, to.left, to.top, to.right - to.left, to.bottom - to.top, SWP_NOZORDER | SWP_NOACTIVATE);
}

bool text_field::press(point, mouse_press) {
    focus(0);
    return false;
}

void text_field::focus(int stop) {
    part::focus(stop);
    if (stop >= 0) take();
    else if (here()) SetFocus(m_tools.window);
}

void text_field::show_ring(bool on) {
    part::show_ring(on);
    if (on) take(); // the panel has just got the keyboard
}

void text_field::take() {
    const HWND now = GetFocus();
    if (m_edit && focused() >= 0 && now && now != m_edit && (now == m_tools.window || IsChild(m_tools.window, now))) SetFocus(m_edit);
}

void text_field::draw(painter& p, const paints& c) {
    const rect& r = area();
    const bool here = this->here();
    p.text(type::body, m_name, {r.left, r.top - field_name_gap - 20, r.right, r.top - field_name_gap}, c.ink);
    p.box(r, corner, c.field);
    p.edge(r, corner, 1, c.field_edge);
    const float line = here ? 2.f : 1.f;
    p.box({r.left + 1, r.bottom - line, r.right - 1, r.bottom}, 0, here ? c.ink : c.field_line);
    take_colours(c);
}

void text_field::take_colours(const paints& c) {
    const auto now = field_of(c);
    if (now == m_colours) return;
    m_colours = now;
    if (m_edit) InvalidateRect(m_edit, nullptr, TRUE);
}

// ---- Its window -------------------------------------------------------------------------------------------------------

LRESULT CALLBACK text_field::procedure(HWND w, UINT m, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR self) {
    try {
        return reinterpret_cast<text_field*>(self)->message(m, wp, lp);
    } catch (const std::exception&) { // out of memory: it stays a plain text field
        return DefSubclassProc(w, m, wp, lp);
    }
}

LRESULT text_field::message(UINT m, WPARAM wp, LPARAM lp) {
    const HWND w = m_edit;
    switch (m) {
    case WM_GETDLGCODE: return DefSubclassProc(w, m, wp, lp) | DLGC_WANTALLKEYS; // else foobar2000's message loop keeps Tab, Enter and Esc
    case WM_COMMAND: // from this window itself, by way of the panel's
        if (HIWORD(wp) == EN_CHANGE && m_do.changed) later(m_do.changed);
        return 0;
    case WM_SYSKEYDOWN:
        if (m_do.key && !alt_gr() && m_do.key(key_now(wp))) return 0;
        break;
    case WM_KEYDOWN:
        if (m_do.key && !alt_gr() && m_do.key(key_now(wp))) return 0;
        if (wp == VK_TAB) return SendMessageW(m_tools.window, m, wp, lp);
        if (wp == VK_RETURN) return later(m_do.entered), 0;
        if (wp == VK_ESCAPE) return later(m_do.escaped), 0;
        break;
    case WM_CHAR:
        if (wp == L'\t' || wp == L'\r' || wp == VK_ESCAPE || wp == ctrl_f || wp == ctrl_backspace) return 0; // done above; Windows would beep
        break;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        // Its frame is another one now, which comes with the next picture.
        if (m == WM_SETFOCUS && focused() < 0) later(m_do.clicked);
        else later([] {});
        break;
    case WM_CTLCOLOREDIT: // panel_window sends them back to where they come from
    case WM_CTLCOLORSTATIC: return coloured(reinterpret_cast<HDC>(wp));
    case WM_PAINT: {
        const LRESULT done = DefSubclassProc(w, m, wp, lp);
        draw_hint();
        return done;
    }
    default: break;
    }
    return DefSubclassProc(w, m, wp, lp);
}

LRESULT text_field::coloured(HDC dc) {
    const COLORREF ground = m_colours.ground;
    SetTextColor(dc, m_colours.ink);
    SetBkColor(dc, ground);
    if (!m_brush || ground != m_brush_colour) {
        if (m_brush) DeleteObject(m_brush);
        m_brush = CreateSolidBrush(ground);
        m_brush_colour = ground;
    }
    return reinterpret_cast<LRESULT>(m_brush);
}

// Windows' own hint (EM_SETCUEBANNER) has a colour of its own, too dark for this ground.
void text_field::draw_hint() {
    if (m_hint.empty() || GetWindowTextLengthW(m_edit)) return;
    const HDC dc = GetDC(m_edit);
    const HGDIOBJ before = SelectObject(dc, m_font);
    SetTextColor(dc, m_colours.hint);
    SetBkMode(dc, TRANSPARENT);
    RECT r{};
    GetClientRect(m_edit, &r);
    DrawTextW(dc, m_hint.c_str(), -1, &r, DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, before);
    ReleaseDC(m_edit, dc);
}

} // namespace segno
