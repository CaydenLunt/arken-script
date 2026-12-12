#ifndef ARKEN_TEST_RUNNER_H
#define ARKEN_TEST_RUNNER_H

#include <stddef.h>

typedef struct TestRunner TestRunner;
typedef void TestCallback(size_t index, const char *name, const char *fixture);

/* Each executable supplies one suite. Callbacks exit on assertion failure. */
extern const struct TestSuite
{
    void (*enumerate)(TestRunner *runner);
    int needs_fixture;
} test_suite;

void test_case(TestRunner *runner, const char *prefix, const char *suffix, TestCallback *run,
               size_t index);

#endif
