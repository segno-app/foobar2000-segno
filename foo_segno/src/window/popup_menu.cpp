#include "window/popup_menu.h"

#include <utility>

namespace segno {
namespace {

// Windows has no documented way to a dark menu. This one is what its own programs use, from Windows 10 on; without it the menu is light.
// The mode counts for the whole program, so it is put back.
class menu_look {
public:
    explicit menu_look(bool dark) {
        if (const HMODULE theme = GetModuleHandleW(L"uxtheme.dll")) {
            m_set = reinterpret_cast<set*>(GetProcAddress(theme, MAKEINTRESOURCEA(135)));
            m_flush = reinterpret_cast<flush*>(GetProcAddress(theme, MAKEINTRESOURCEA(136)));
        }
        if (!m_set || !m_flush) return;
        constexpr int force_dark = 2, force_light = 3;
        m_before = m_set(dark ? force_dark : force_light);
        m_flush();
    }
    ~menu_look() {
        if (!m_set || !m_flush) return;
        m_set(m_before);
        m_flush();
    }
    menu_look(const menu_look&) = delete;
    menu_look& operator=(const menu_look&) = delete;

private:
    using set = int WINAPI(int);
    using flush = void WINAPI();
    set* m_set = nullptr;
    flush* m_flush = nullptr;
    int m_before = 0;
};

} // namespace

HMENU make_menu(const menu& m, std::vector<const menu_item*>& choices) {
    const HMENU made = CreatePopupMenu();
    for (const menu_item& item : m) {
        if (item.words.empty()) {
            AppendMenuW(made, MF_SEPARATOR, 0, nullptr);
            continue;
        }
        std::wstring words;
        for (const wchar_t c : item.words) words.append(c == L'&' ? 2 : 1, c); // it is no key in a name
        if (!item.keys.empty()) words += L'\t' + item.keys;
        if (!item.more.empty()) {
            AppendMenuW(made, MF_POPUP, reinterpret_cast<UINT_PTR>(make_menu(item.more, choices)), words.c_str());
            continue;
        }
        choices.push_back(&item);
        AppendMenuW(made, MF_STRING | (item.checked ? MF_CHECKED : 0u) | (item.run ? 0u : MF_GRAYED), choices.size(), words.c_str());
    }
    return made;
}

void show_menu(HWND owner, POINT at, const menu& m, bool dark) {
    std::vector<const menu_item*> choices;
    const HMENU made = make_menu(m, choices);
    int chosen = 0;
    {
        const menu_look look(dark);
        chosen = TrackPopupMenuEx(made, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, at.x, at.y, owner, nullptr);
    }
    DestroyMenu(made); // with those at its side
    if (chosen > 0) choices[static_cast<size_t>(chosen) - 1]->run();
}

} // namespace segno
