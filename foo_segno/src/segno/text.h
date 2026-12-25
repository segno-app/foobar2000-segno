#pragma once

#include <string>
#include <string_view>

namespace segno {

// Segno and foobar2000 speak UTF-8, Windows and the pages UTF-16. What is damaged becomes U+FFFD, never an error.
std::wstring wide(std::string_view utf8);
std::string utf8(std::wstring_view wide);

} // namespace segno
