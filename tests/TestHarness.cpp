#include "TestHarness.hpp"

#include <cstring>
#include <iostream>

namespace phxtest {

std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

TestContext& context() {
    static TestContext ctx;
    return ctx;
}

void reportFailure(const char* file, int line, const std::string& message) {
    ++context().failures;
    std::cerr << "  [FAIL] " << context().currentTest << "\n         " << file << ':' << line
              << ": " << message << '\n';
}

int runAll(int argc, char** argv) {
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int executed = 0;
    int failedTests = 0;
    for (const auto& test : registry()) {
        if (filter && test.name.find(filter) == std::string::npos) continue;
        context().currentTest = test.name;
        const int before = context().failures;
        std::cout << "[ RUN      ] " << test.name << '\n';
        try {
            test.fn();
        } catch (const std::exception& e) {
            reportFailure(__FILE__, __LINE__,
                          std::string("uncaught exception: ") + e.what());
        } catch (...) {
            reportFailure(__FILE__, __LINE__, "uncaught unknown exception");
        }
        ++executed;
        if (context().failures != before) {
            ++failedTests;
            std::cout << "[ FAILED   ] " << test.name << '\n';
        } else {
            std::cout << "[       OK ] " << test.name << '\n';
        }
    }
    std::cout << "\n" << (context().checks - context().failures) << "/" << context().checks
              << " checks passed, " << executed << " tests executed, " << failedTests
              << " failed\n";
    return failedTests == 0 && executed > 0 ? 0 : 1;
}

} // namespace phxtest

int main(int argc, char** argv) { return phxtest::runAll(argc, argv); }
