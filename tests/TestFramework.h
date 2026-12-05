#pragma once

#include <cmath>
#include <string>

#include "common/Error.h"

namespace test {

// test se sam prijavljuje pri pokretanju
struct Registrar {
    Registrar(const char* name, void (*function)());
};

void reportFailure(const char* file, int line, const std::string& text);

}

#define TEST(name) \
    static void name(); \
    static test::Registrar registrar_##name(#name, name); \
    static void name()

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            test::reportFailure(__FILE__, __LINE__, #condition); \
        } \
    } while (false)

#define CHECK_NEAR(actual, expected, tolerance) \
    do { \
        if (std::fabs((actual) - (expected)) > (tolerance)) { \
            test::reportFailure(__FILE__, __LINE__, #actual " nije blizu " #expected); \
        } \
    } while (false)

#define CHECK_THROWS(statement, expectedText) \
    do { \
        bool wasThrown = false; \
        try { \
            statement; \
        } catch (const veo::StegoError& error) { \
            wasThrown = std::string(error.what()).find(expectedText) != std::string::npos; \
        } \
        if (!wasThrown) { \
            test::reportFailure(__FILE__, __LINE__, #statement " nije prijavio gresku " expectedText); \
        } \
    } while (false)
