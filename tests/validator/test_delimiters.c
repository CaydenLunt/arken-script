#include "../test_runner.h"
#include "../../compiler/frontend/validator/validator.h"
#include <stdlib.h>
#include <string.h>

#define CHECK(c)                                                                                   \
    do                                                                                             \
    {                                                                                              \
        if (!(c))                                                                                  \
        {                                                                                          \
            fprintf(stderr, "%s:%d: FAIL: %s\n", __FILE__, __LINE__, #c);                          \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

static void check(const char *text, bool valid, size_t line, size_t column)
{
    /* Arrange */
    FILE *source = tmpfile();
    ValidatorDiagnostic diagnostic;
    CHECK(source != NULL);
    CHECK(fwrite(text, 1, strlen(text), source) == strlen(text));
    rewind(source);
    /* Act */
    bool result = validator_validate_delimiters(source, &diagnostic);
    /* Assert */
    CHECK(result == valid);
    CHECK(diagnostic.line == line && diagnostic.column == column);
    CHECK((diagnostic.message == NULL) == valid);
    CHECK(fclose(source) == 0);
}

static void run(size_t index, const char *name, const char *fixture)
{
    (void)index;
    (void)name;
    check("", true, 0, 0);
    check("{([])}", true, 0, 0);
    check("a / (b + c); // ([{\n/* } */ \"([{}\" '}'", true, 0, 0);
    check("\"escaped \\\" [\" '\\'' '\\\\'", true, 0, 0);
    check("([)]", false, 1, 3);
    check("}\n", false, 1, 1);
    check("\n{", false, 2, 1);
    check("/* open", false, 1, 1);
    check("\"open", false, 1, 1);
    check("'open", false, 1, 1);
    check("\"line\nbreak\"", false, 1, 1);
    {
        FILE *source = fopen(fixture, "rb");
        ValidatorDiagnostic diagnostic;
        CHECK(source != NULL);
        CHECK(validator_validate_delimiters(source, &diagnostic));
        CHECK(fclose(source) == 0);
    }
}

static void enumerate(TestRunner *runner)
{
    test_case(runner, "", "validator.delimiters", run, 0);
}

const struct TestSuite test_suite = {enumerate, 1};
