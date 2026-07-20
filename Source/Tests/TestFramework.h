#pragma once
#include "Core/CoreTypes.h"
#include "Core/Debug/Log.h"

// Zero-dependency test harness (docs/08 §A): TEST(name) { ...CHECK(expr)... }
// Registration uses the same intrusive-static-list pattern as the console.

struct TestCase {
    const char* szName;
    void (*fn)(struct TestContext&);
    TestCase* pNext;
    TestCase(const char* name, void (*f)(TestContext&));
};

struct TestContext {
    u32 cChecks = 0;
    u32 cFailures = 0;
    const char* szCurrent = nullptr;
};

TestCase*& TestListHead();
int RunAllTests();

#define TEST(name) \
    static void Test_##name(TestContext& ctx); \
    static TestCase s_test_##name(#name, &Test_##name); \
    static void Test_##name([[maybe_unused]] TestContext& ctx)

#define CHECK(expr) \
    do { \
        ++ctx.cChecks; \
        if (!(expr)) { \
            ++ctx.cFailures; \
            LOG_ERROR(Core, "  CHECK FAILED [%s] %s (%s:%d)", ctx.szCurrent, #expr, __FILE__, __LINE__); \
        } \
    } while (0)
