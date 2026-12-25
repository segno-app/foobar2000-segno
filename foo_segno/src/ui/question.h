#pragma once

#include "segno/service.h"

#include <functional>
#include <string>
#include <vector>

namespace segno {

// What a dialog asks before something is done. `run` holds what was shown.
struct question {
    std::wstring title;
    std::vector<std::wstring> lines;
    std::wstring button;      // which does it; the other one is Cancel
    std::wstring field, text; // the name of a text field and what is in it at first; without a name there is none
    // The words of the field, without spaces at their ends. The dialog stays until it is done, and says why it is not; without `fault` it
    // goes in any case, and a notice says it.
    std::function<void(std::wstring, service::life, told)> run;
    std::function<std::wstring(outcome)> fault;
};

} // namespace segno
