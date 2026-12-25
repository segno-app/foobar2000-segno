#pragma once

#include "ui/root.h"

#include <functional>
#include <memory>
#include <optional>

namespace segno {

// Tells Windows' UI Automation, and by it a screen reader, what a panel shows (FB-UI-06). Made by hand because Windows sees one window
// without anything in it. The panel's parts are groups with their names, in them stands what the Tab key reaches, and in a list its
// rows. Windows' own text fields speak for themselves. A menu is a panel too (window/popup_menu.h), with its entries.
//
// UI thread only, elements too: UI Automation brings its calls to the thread that has made them, when that is a COM apartment as
// foobar2000's main thread is. panel_window owns this. The elements belong to whoever holds them and can outlive page and panel:
// they are numbers, and what these stand for is looked up in every call. When that has become something else, another song or another
// device, the element is no longer there: a screen reader never does something to what it has not read.
class automation {
public:
    // act: does something to what is shown as a message of the window does it, with its time and its next frame.
    enum class kind { panel, menu };
    automation(HWND window, root& shown, std::function<void(const std::function<void()>&)> act, kind is = kind::panel, std::wstring name = L"Segno");
    ~automation();
    automation(const automation&) = delete;
    automation& operator=(const automation&) = delete;

    std::optional<LRESULT> asked(WPARAM wp, LPARAM lp) const; // WM_GETOBJECT
    // After everything that can have changed something: while somebody listens, what has the keyboard is told when it is another one or
    // is different now, and the words that have come. A slider's value only after a key: a song's place changes all the time.
    void follow(bool key);
    void opened(); // a menu is there

    struct panel;
    struct place { // in the panel: a part's number, a stop of it, a row of that; 0 and -1: the whole of it
        int part = 0, stop = -1, row = -1;
        std::string id; // spoken::id
        bool operator==(const place&) const = default;
    };

private:
    const std::shared_ptr<panel> m_panel; // with the elements
    place m_place;                        // what was told last
    spoken m_told;
    bool m_key = false;
    std::vector<said_words> m_said;
};

} // namespace segno