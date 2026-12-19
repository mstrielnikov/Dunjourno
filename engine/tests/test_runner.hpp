#pragma once

/**
 * @file test_runner.hpp
 * @brief Tiny dependency-free headless unit test harness.
 *
 *   TEST(name) { CHECK(cond); CHECK_EQ(a, b); CHECK_NEAR(a, b, eps); }
 */

#include <cmath>
#include <cstdio>
#include <functional>
#include <utility>
#include <vector>

namespace dj_test {

struct TestCase {
    const char* name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

inline int& failures() {
    static int count = 0;
    return count;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> fn) {
        registry().push_back({ name, std::move(fn) });
    }
};

inline void report(bool ok, const char* expr, const char* file, int line) {
    if (!ok) {
        ++failures();
        std::printf("    FAIL %s:%d: %s\n", file, line, expr);
    }
}

} // namespace dj_test

#define DJ_CONCAT_INNER(a, b) a##b
#define DJ_CONCAT(a, b) DJ_CONCAT_INNER(a, b)

#define TEST(name)                                                              \
    static void name();                                                         \
    static ::dj_test::Registrar DJ_CONCAT(registrar_, name)(#name, name);       \
    static void name()

#define CHECK(cond) ::dj_test::report(static_cast<bool>(cond), #cond, __FILE__, __LINE__)
#define CHECK_EQ(a, b) ::dj_test::report((a) == (b), #a " == " #b, __FILE__, __LINE__)
#define CHECK_NEAR(a, b, eps) ::dj_test::report(std::fabs((a) - (b)) <= (eps), #a " ~= " #b, __FILE__, __LINE__)
