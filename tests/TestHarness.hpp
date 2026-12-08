#pragma once

// Tiny zero-dependency test harness. Tests self-register with TEST_CASE and
// are executed by runAll(); CHECK/CHECK_NEAR report failures without aborting
// so a single test run lists every problem.

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace phxtest {

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

struct TestContext {
    std::string currentTest;
    int checks = 0;
    int failures = 0;
};

std::vector<TestCase>& registry();
TestContext& context();
int runAll(int argc, char** argv);

struct Registrar {
    Registrar(std::string name, std::function<void()> fn) {
        registry().push_back({std::move(name), std::move(fn)});
    }
};

void reportFailure(const char* file, int line, const std::string& message);

} // namespace phxtest

#define PHX_TEST_CONCAT_INNER(a, b) a##b
#define PHX_TEST_CONCAT(a, b) PHX_TEST_CONCAT_INNER(a, b)

#define TEST_CASE(name)                                                          \
    static void PHX_TEST_CONCAT(phx_test_fn_, __LINE__)();                       \
    static ::phxtest::Registrar PHX_TEST_CONCAT(phx_test_reg_, __LINE__)(        \
        name, &PHX_TEST_CONCAT(phx_test_fn_, __LINE__));                         \
    static void PHX_TEST_CONCAT(phx_test_fn_, __LINE__)()

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++::phxtest::context().checks;                                            \
        if (!(cond)) ::phxtest::reportFailure(__FILE__, __LINE__, #cond);         \
    } while (0)

#define CHECK_MSG(cond, msg)                                                     \
    do {                                                                         \
        ++::phxtest::context().checks;                                            \
        if (!(cond))                                                             \
            ::phxtest::reportFailure(__FILE__, __LINE__,                          \
                                     std::string(#cond) + " - " + (msg));          \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                                    \
    do {                                                                         \
        ++::phxtest::context().checks;                                            \
        const auto _a = (a);                                                      \
        const auto _b = (b);                                                      \
        const auto _d = (_a > _b ? _a - _b : _b - _a);                            \
        if (_d > (eps)) {                                                        \
            ::phxtest::reportFailure(__FILE__, __LINE__,                          \
                std::string(#a " ~= " #b) + " (got " + std::to_string(_a) +       \
                " vs " + std::to_string(_b) + ")");                               \
        }                                                                        \
    } while (0)

#define CHECK_EQ(a, b)                                                           \
    do {                                                                         \
        ++::phxtest::context().checks;                                            \
        if (!((a) == (b)))                                                       \
            ::phxtest::reportFailure(__FILE__, __LINE__, #a " == " #b);           \
    } while (0)
