#include "Tests/TestFramework.h"

TestCase*& TestListHead() { static TestCase* s_pHead = nullptr; return s_pHead; }

TestCase::TestCase(const char* name, void (*f)(TestContext&))
    : szName(name), fn(f)
{
    pNext = TestListHead();
    TestListHead() = this;
}

int RunAllTests()
{
    u32 cTests = 0, cFailed = 0;
    for (TestCase* p = TestListHead(); p; p = p->pNext) {
        TestContext ctx;
        ctx.szCurrent = p->szName;
        p->fn(ctx);
        ++cTests;
        if (ctx.cFailures) {
            ++cFailed;
            LOG_ERROR(Core, "FAIL %s (%u/%u checks failed)", p->szName, ctx.cFailures, ctx.cChecks);
        } else {
            LOG_INFO(Core, "ok   %s (%u checks)", p->szName, ctx.cChecks);
        }
    }
    LOG_INFO(Core, "---- %u tests, %u failed ----", cTests, cFailed);
    return int(cFailed);
}

int main()
{
    return RunAllTests();
}
