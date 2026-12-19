#include <cstdio>

#include "test_runner.hpp"

int main() {
    int failed_tests = 0;
    for (const auto& tc : dj_test::registry()) {
        const int before = dj_test::failures();
        tc.fn();
        if (dj_test::failures() == before) {
            std::printf("[ OK ] %s\n", tc.name);
        } else {
            ++failed_tests;
            std::printf("[FAIL] %s\n", tc.name);
        }
    }

    std::printf("\n%zu tests, %d failed, %d failed checks\n",
                dj_test::registry().size(), failed_tests, dj_test::failures());
    return failed_tests == 0 ? 0 : 1;
}
