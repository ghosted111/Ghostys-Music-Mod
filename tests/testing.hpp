// Tiny self-contained test harness (no external dependencies).
#pragma once

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace t {

struct Case {
    const char* name;
    std::function<void()> fn;
};

std::vector<Case>& registry();
int& failures();

struct Reg {
    Reg(const char* n, std::function<void()> f) { registry().push_back({n, std::move(f)}); }
};

} // namespace t

#define TEST_CAT2(a, b) a##b
#define TEST_CAT(a, b) TEST_CAT2(a, b)
#define TEST(name)                                                    \
    static void TEST_CAT(test_fn_, __LINE__)();                       \
    static ::t::Reg TEST_CAT(test_reg_, __LINE__)(name, &TEST_CAT(test_fn_, __LINE__)); \
    static void TEST_CAT(test_fn_, __LINE__)()

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "  CHECK failed: %s  (%s:%d)\n", #cond, __FILE__, __LINE__); \
            ++::t::failures();                                                            \
        }                                                                                 \
    } while (0)

#define CHECK_EQ(a, b)                                                                                    \
    do {                                                                                                  \
        const auto _va = (a);                                                                             \
        const auto _vb = (b);                                                                             \
        if (!(_va == _vb)) {                                                                              \
            std::fprintf(stderr, "  CHECK_EQ failed: %s == %s  (%s:%d)\n", #a, #b, __FILE__, __LINE__); \
            ++::t::failures();                                                                            \
        }                                                                                                 \
    } while (0)
