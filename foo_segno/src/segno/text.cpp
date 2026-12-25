#include "segno/text.h"

#include <windows.h>

namespace segno {

std::wstring wide(std::string_view utf8) {
    std::wstring out(utf8.size(), L'\0');
    const int size = static_cast<int>(utf8.size());
    out.resize(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, utf8.data(), size, out.data(), size)));
    return out;
}

std::string utf8(std::wstring_view wide) {
    std::string out(wide.size() * 3, '\0');
    out.resize(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), out.data(),
                                                       static_cast<int>(out.size()), nullptr, nullptr)));
    return out;
}

} // namespace segno
