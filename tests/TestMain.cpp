#include <exception>
#include <iostream>
#include <vector>

#include "TestFramework.h"

namespace test {

namespace {

struct TestCase {
    const char* name;
    void (*function)();
};

std::vector<TestCase>& allTests() {
    static std::vector<TestCase> tests;
    return tests;
}

int failureCount = 0;

}

Registrar::Registrar(const char* name, void (*function)()) {
    allTests().push_back({name, function});
}

void reportFailure(const char* file, int line, const std::string& text) {
    failureCount++;
    std::cout << "  PAD " << file << " linija " << line << " " << text << "\n";
}

}

int main() {
    int failedTests = 0;
    for (const auto& testCase : test::allTests()) {
        int failuresBefore = test::failureCount;
        try {
            testCase.function();
        } catch (const std::exception& error) {
            test::reportFailure(testCase.name, 0, std::string("neocekivan izuzetak ") + error.what());
        }
        bool passed = test::failureCount == failuresBefore;
        std::cout << (passed ? "ok " : "PAD ") << testCase.name << "\n";
        if (!passed) {
            failedTests++;
        }
    }
    size_t total = test::allTests().size();
    std::cout << "\nProslo " << total - failedTests << " od " << total << " testova\n";
    return failedTests == 0 ? 0 : 1;
}
