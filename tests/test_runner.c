#include "test_runner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct TestRunner
{
    const char *selection;
    const char *fixture;
    int list;
    size_t matches;
};

void test_case(TestRunner *runner, const char *prefix, const char *suffix, TestCallback *run,
               size_t index)
{
    char name[128];
    int length = snprintf(name, sizeof name, "%s%s", prefix, suffix);
    if (length < 0 || (size_t)length >= sizeof name)
    {
        fprintf(stderr, "Invalid test name: %s%s\n", prefix, suffix);
        exit(EXIT_FAILURE);
    }
    if (runner->selection && strcmp(runner->selection, name) != 0)
        return;
    if (runner->selection && runner->matches)
    {
        fprintf(stderr, "Duplicate test name: %s\n", name);
        exit(EXIT_FAILURE);
    }
    ++runner->matches;
    if (runner->list)
        puts(name);
    else
    {
        run(index, name, runner->fixture);
        printf("PASS: %s\n", name);
    }
}

int main(int argc, char **argv)
{
    TestRunner runner = {0};
    if (argc > 1 && strcmp(argv[1], "--list") == 0)
    {
        if (argc != 2)
            goto usage;
        runner.list = 1;
    }
    else
    {
        int required = 1 + test_suite.needs_fixture;
        if (argc < required || argc > required + 1)
            goto usage;
        if (test_suite.needs_fixture)
            runner.fixture = argv[argc - 1];
        if (argc > required)
            runner.selection = argv[1];
    }
    test_suite.enumerate(&runner);
    if (runner.matches)
        return EXIT_SUCCESS;
    fprintf(stderr, "No matching tests\n");
usage:
    fprintf(stderr, "Usage: %s --list | %s [test-name]%s\n", argv[0], argv[0],
            test_suite.needs_fixture ? " fixture" : "");
    return EXIT_FAILURE;
}
