#include "test.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#ifdef _DEBUG
#include <crtdbg.h>
#endif

static int failed = 0;

void check(bool ok, const char* what, std::source_location at) {
    if (ok) return;
    ++failed;
    const char* const file = std::strrchr(at.file_name(), '\\');
    std::printf("  failed: %s (%s:%u)\n", what, file ? file + 1 : at.file_name(), static_cast<unsigned>(at.line()));
}

// A crash says in which test. Otherwise it would take along what is printed and not yet written.
static const char* running = "";
static LONG WINAPI crashed(EXCEPTION_POINTERS* e) {
    std::printf("crashed (%lX) in: %s\n", e->ExceptionRecord->ExceptionCode, running);
    std::fflush(stdout);
    std::_Exit(3);
}

#ifdef _DEBUG
// What the libraries refuse ends the tests with its place. A window about it would wait for somebody for ever.
static int refused(int, char* words, int*) {
    std::printf("%s\nin: %s\n", words, running);
    std::fflush(stdout);
    std::_Exit(3);
}
#endif

int show_window(); // show.cpp

int main(int count, char** words) {
    if (count == 2 && std::strcmp(words[1], "--show") == 0) return show_window();
    SetUnhandledExceptionFilter(crashed);
#ifdef _DEBUG
    _CrtSetReportHook(refused);
#endif
    int bad = 0;
    for (const auto& t : test::all()) {
        const int before = failed;
        running = t.name;
        try {
            t.run();
        } catch (const test_ends&) {}
        if (failed == before) continue;
        ++bad;
        std::printf("FAILED: %s\n", t.name);
    }
    std::printf("%zu unit tests, %d failed\n", test::all().size(), bad);
    return bad ? 1 : 0;
}
