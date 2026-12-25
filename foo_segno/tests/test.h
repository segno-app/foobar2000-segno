#pragma once

#include <cmath>
#include <source_location>
#include <vector>

// Just enough for a list of tests: a framework would be one more dependency.
struct test {
    const char* name;
    void (*run)();
    static std::vector<test>& all() {
        static std::vector<test> tests;
        return tests;
    }
};
void check(bool ok, const char* what, std::source_location at = std::source_location::current());
inline bool near_to(float a, float b, float by = 0.01f) { return std::abs(a - b) <= by; }

#define TEST(id, name)                                                                                                                \
    static void id();                                                                                                                 \
    static const int id##_listed = (test::all().push_back({name, id}), 0);                                                             \
    static void id()
#define CHECK(x) check(static_cast<bool>(x), #x)
