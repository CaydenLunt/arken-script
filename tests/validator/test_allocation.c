#include "../test_runner.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check(bool condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "%s:%d: allocation diagnostic check failed\n", __FILE__, line);
        exit(EXIT_FAILURE);
    }
}

#define CHECK(condition) check((condition), __LINE__)

/* Only the validator buffer and stack in this executable see injected faults. */
static size_t remaining;

static void *test_realloc(void *pointer, size_t size)
{
    if (!remaining)
        return NULL;
    --remaining;
    return realloc(pointer, size);
}

#define malloc(size) test_realloc(NULL, size)
#define realloc(pointer, size) test_realloc(pointer, size)
#include "../../compiler/frontend/validator/linked_list.c"
#include "../../compiler/frontend/validator/validator.c"
#undef realloc
#undef malloc

static void check_failure(bool (*validate_source)(FILE *, ValidatorDiagnostic *), size_t allowed,
                          size_t line, size_t column, const char *message)
{
    /* Arrange a nested stack and enough padding to force buffer growth. */
    FILE *source = tmpfile();
    ValidatorDiagnostic diagnostic;
    CHECK(source != NULL);
    CHECK(fputs("(\r\n  [", source) >= 0);
    for (size_t i = 0; i < 4096; ++i)
        CHECK(fputc(' ', source) != EOF);
    rewind(source);
    remaining = allowed;

    /* Act */
    bool valid = validate_source(source, &diagnostic);

    /* Assert */
    CHECK(!valid && diagnostic.code == VALIDATOR_DIAG_ALLOCATION);
    CHECK(diagnostic.line == line && diagnostic.column == column);
    CHECK(diagnostic.message && strcmp(diagnostic.message, message) == 0);
    CHECK(fclose(source) == 0);
}

static void run(size_t index, const char *name, const char *fixture)
{
    (void)index;
    (void)name;
    (void)fixture;
    for (size_t allowed = 0; allowed < 2; ++allowed)
    {
        check_failure(validator_validate, allowed, 1, 1, "out of memory reading source");
        check_failure(validator_validate_delimiters, allowed, 1, 1, "out of memory reading source");
    }
    check_failure(validator_validate_delimiters, 2, 1, 1, "out of memory tracking delimiters");
    check_failure(validator_validate_delimiters, 3, 2, 3, "out of memory tracking delimiters");
}

static void enumerate(TestRunner *runner)
{
    test_case(runner, "", "validator.allocation", run, 0);
}

const struct TestSuite test_suite = {enumerate, 0};
