#pragma once

// A deliberately tiny test harness. No gtest, no Catch2, nothing to install.
// You need g++ and make and that is the whole toolchain.

#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace tf {

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> r;
    return r;
}

inline int& failure_count() {
    static int f = 0;
    return f;
}

inline bool& current_failed() {
    static bool f = false;
    return f;
}

struct Registrar {
    Registrar(const std::string& name, std::function<void()> fn) {
        registry().push_back({name, std::move(fn)});
    }
};

inline int run_all() {
    int passed = 0;
    int failed = 0;

    for (auto& tc : registry()) {
        current_failed() = false;
        try {
            tc.fn();
        } catch (const std::exception& e) {
            current_failed() = true;
            std::cout << "  [threw] " << e.what() << "\n";
        }

        if (current_failed()) {
            std::cout << "FAIL  " << tc.name << "\n";
            ++failed;
        } else {
            std::cout << "ok    " << tc.name << "\n";
            ++passed;
        }
    }

    std::cout << "\n" << passed << " passed, " << failed << " failed, "
              << (passed + failed) << " total\n";
    return failed == 0 ? 0 : 1;
}

}  // namespace tf

#define TEST(name)                                                    \
    static void name();                                               \
    static tf::Registrar registrar_##name(#name, name);               \
    static void name()

#define CHECK(cond)                                                   \
    do {                                                              \
        if (!(cond)) {                                                \
            tf::current_failed() = true;                              \
            std::cout << "  expected: " << #cond                      \
                      << "  (line " << __LINE__ << ")\n";             \
        }                                                             \
    } while (0)

#define CHECK_EQ(a, b)                                                \
    do {                                                              \
        auto _a = (a);                                                \
        auto _b = (b);                                                \
        if (!(_a == _b)) {                                            \
            tf::current_failed() = true;                              \
            std::cout << "  expected " << #a << " == " << #b          \
                      << "  got " << _a << " vs " << _b               \
                      << "  (line " << __LINE__ << ")\n";             \
        }                                                             \
    } while (0)

// REQUIRE is CHECK that gives up on the rest of the test when it fails.
// Use it for preconditions -- above all, before indexing into a container
// whose size you just asserted. Otherwise a wrong size turns a clean test
// failure into a segfault.
#define REQUIRE_EQ(a, b)                                              \
    do {                                                              \
        auto _a = (a);                                                \
        auto _b = (b);                                                \
        if (!(_a == _b)) {                                            \
            tf::current_failed() = true;                              \
            std::cout << "  required " << #a << " == " << #b          \
                      << "  got " << _a << " vs " << _b               \
                      << "  (line " << __LINE__ << ")\n";             \
            return;                                                   \
        }                                                             \
    } while (0)

#define REQUIRE(cond)                                                 \
    do {                                                              \
        if (!(cond)) {                                                \
            tf::current_failed() = true;                              \
            std::cout << "  required: " << #cond                      \
                      << "  (line " << __LINE__ << ")\n";             \
            return;                                                   \
        }                                                             \
    } while (0)
