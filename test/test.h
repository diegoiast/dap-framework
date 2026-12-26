#pragma once

// A minimal test framework. Each test file is a program: it runs all of its tests, and
// fails if one of the checks failed.

#include <exception>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace test {

struct Test {
    std::string name;
    std::function<void()> run;
};

inline std::vector<Test> tests;
inline int failures = 0;

struct Registration {
    Registration(const char *name, std::function<void()> run) { tests.push_back({name, run}); }
};

inline void check(bool passed, const char *text, const char *file, int line) {
    if (!passed) {
        failures++;
        std::cout << file << ":" << line << ": failed: " << text << "\n";
    }
}

template <typename Actual, typename Expected>
void checkEqual(const Actual &actual, const Expected &expected, const char *text, const char *file,
                int line) {
    check(actual == expected, text, file, line);
    if (!(actual == expected)) {
        std::cout << "    actual:   " << actual << "\n    expected: " << expected << "\n";
    }
}

inline int runAll() {
    for (const auto &test : tests) {
        auto before = failures;
        try {
            test.run();
        } catch (const std::exception &e) {
            failures++;
            std::cout << "exception: " << e.what() << "\n";
        }
        std::cout << (failures == before ? "ok      " : "FAILED  ") << test.name << "\n";
    }
    return failures == 0 ? 0 : 1;
}

} // namespace test

#define TEST(name)                                                                                 \
    static void name();                                                                            \
    static const test::Registration name##Registration(#name, name);                               \
    static void name()

#define CHECK(condition) test::check(static_cast<bool>(condition), #condition, __FILE__, __LINE__)
#define CHECK_EQUAL(actual, expected)                                                              \
    test::checkEqual(actual, expected, #actual " == " #expected, __FILE__, __LINE__)

#define TEST_MAIN()                                                                                \
    int main() { return test::runAll(); }
