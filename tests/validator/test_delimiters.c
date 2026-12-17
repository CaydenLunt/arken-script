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

#define check(text, valid, line, column)                                                           \
    check_bytes(text, sizeof(text) - 1, valid, line, column, NULL)
#define CHECK_NUL(text, line, column)                                                              \
    check_bytes(text, sizeof(text) - 1, false, line, column, "unexpected NUL byte")

static void check_bytes(const char *text, size_t length, bool valid, size_t line, size_t column,
                        const char *message)
{
    /* Arrange */
    FILE *source = tmpfile();
    ValidatorDiagnostic diagnostic;
    CHECK(source != NULL);
    CHECK(fwrite(text, 1, length, source) == length);
    rewind(source);
    /* Act */
    bool result = validator_validate_delimiters(source, &diagnostic);
    /* Assert */
    CHECK(result == valid);
    CHECK(diagnostic.line == line && diagnostic.column == column);
    CHECK((diagnostic.message == NULL) == valid);
    if (message != NULL)
        CHECK(strcmp(diagnostic.message, message) == 0);
    CHECK(fclose(source) == 0);
}

static void run(size_t index, const char *name, const char *fixture)
{
    (void)index;
    (void)name;
    check("++['ab' \"\\q]\" /*)*/]//{", true, 0, 0);
    check("(\r\n\"x\\", false, 2, 1);
    check("/*]*/\n[//)", false, 2, 1);
    CHECK_NUL("// x\0y\n", 1, 5);
    CHECK_NUL("/*\nx\0*/", 2, 2);
    CHECK_NUL("/* x\0", 1, 5);
    CHECK_NUL("\0", 1, 1);
    CHECK_NUL("void f() {}\0", 1, 12);
    CHECK_NUL("void\0f() {}", 1, 5);
    CHECK_NUL(" \t\0 ", 1, 3);
    CHECK_NUL("\n\0\0", 2, 1);
    CHECK_NUL("\"a\0b\"", 1, 3);
    CHECK_NUL("'\0'", 1, 2);
    CHECK_NUL("\"\\\0\"", 1, 3);
    CHECK_NUL("'\\\0'", 1, 3);
    CHECK_NUL("\"x\0", 1, 3);
    CHECK_NUL("'\0", 1, 2);
    check("\"\\0\" '\\0'", true, 0, 0);
    check_bytes(")\0", 2, false, 1, 1, "unexpected closing delimiter");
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
