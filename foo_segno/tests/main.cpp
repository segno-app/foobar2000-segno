#include "test.h"

#include <cstdio>
#include <cstring>

static int failed = 0;

void check(bool ok, const char* what, std::source_location at) {
    if (ok) return;
    ++failed;
    const char* const file = std::strrchr(at.file_name(), '\\');
    std::printf("  failed: %s (%s:%u)\n", what, file ? file + 1 : at.file_name(), static_cast<unsigned>(at.line()));
}

int show_window(); // show.cpp

int main(int count, char** words) {
    if (count == 2 && std::strcmp(words[1], "--show") == 0) return show_window();
    int bad = 0;
    for (const auto& t : test::all()) {
        const int before = failed;
        t.run();
        if (failed == before) continue;
        ++bad;
        std::printf("FAILED: %s\n", t.name);
    }
    std::printf("%zu unit tests, %d failed\n", test::all().size(), bad);
    return bad ? 1 : 0;
}
