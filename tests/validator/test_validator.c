#include "../test_runner.h"
#include "../../compiler/frontend/validator/validator.h"
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do                                                                                             \
    {                                                                                              \
        if (!(condition))                                                                          \
        {                                                                                          \
            fprintf(stderr, "%s:%d: FAIL: %s\n", __FILE__, __LINE__, #condition);                  \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

#define check_source(text, valid, line, column)                                                    \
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
    bool result = validator_validate(source, &diagnostic);
    /* Assert */
    CHECK(result == valid);
    if (valid)
    {
        CHECK(diagnostic.message == NULL);
        CHECK(diagnostic.line == 0 && diagnostic.column == 0);
    }
    else
    {
        CHECK(diagnostic.message != NULL);
        CHECK(diagnostic.line == line && diagnostic.column == column);
    }
    if (message != NULL)
        CHECK(strcmp(diagnostic.message, message) == 0);
    CHECK(fclose(source) == 0);
}

static void run(size_t index, const char *name, const char *fixture)
{
    (void)index;
    (void)name;
    check_source("class import(bool while){return/*x*/;}//tail", true, 0, 0);
    check_source("void f(){\r\n//end", false, 2, 6);
    check_bytes("void @", 6, false, 1, 6, "expected function name");
    CHECK_NUL("// x\0y\n", 1, 5);
    CHECK_NUL("/*\nx\0*/", 2, 2);
    CHECK_NUL("/* x\0", 1, 5);
    CHECK_NUL("\0", 1, 1);
    CHECK_NUL("void f() {}\0", 1, 12);
    CHECK_NUL("void\0f() {}", 1, 5);
    CHECK_NUL(" \t\0 ", 1, 3);
    CHECK_NUL("\n\0\0", 2, 1);
    check_source("// \\0", true, 0, 0);
    check_bytes("@\0", 2, false, 1, 1, "expected function return type");
    static const char *invalid[] = {
        "void () {}",    "void f(type) {}",   "void f(type x,) {}", "void f(type x type y) {}",
        "void f[] {}",   "void f() {]}",      "void f() {} }",      "void f() {return 1;}",
        "void f() {x;}", "void f() {\"}\";}", "void f() {return}",  "void f() {",
        "void f()",      "void f() {} junk",  "void return() {}"};
    size_t i;
    check_source("", true, 0, 0);
    check_source("void f() {}", true, 0, 0);
    check_source("type f(type x, Other y) {return;} void g() {}", true, 0, 0);
    check_source("// } (\r\nvoid /* ignored } */ f() { /* ( */ return; }", true, 0, 0);
    check_source("void f() {return; return;} // end", true, 0, 0);
    check_source("void f() {\nreturn\n}", false, 3, 1);
    check_source("void f() {", false, 1, 11);
    check_source("/* unfinished", false, 1, 1);
    check_source("void f() {}\n@", false, 2, 1);
    check_source("void broken() { return }\n", false, 1, 24);
    for (i = 0; i < sizeof invalid / sizeof invalid[0]; ++i)
    {
        FILE *source = tmpfile();
        ValidatorDiagnostic diagnostic;
        CHECK(source != NULL);
        CHECK(fputs(invalid[i], source) >= 0);
        rewind(source);
        CHECK(!validator_validate(source, &diagnostic));
        CHECK(diagnostic.message != NULL);
        CHECK(diagnostic.line > 0 && diagnostic.column > 0);
        CHECK(fclose(source) == 0);
    }
    /* Embedded NUL is an invalid byte, not an early end of input. */
    {
        FILE *source = tmpfile();
        ValidatorDiagnostic diagnostic;
        CHECK(source != NULL);
        CHECK(fwrite("void f() {}\0}", 1, 13, source) == 13);
        rewind(source);
        CHECK(!validator_validate(source, &diagnostic));
        CHECK(diagnostic.column == 12);
        CHECK(fclose(source) == 0);
    }
    {
        FILE *source = fopen(fixture, "rb");
        ValidatorDiagnostic diagnostic;
        CHECK(source != NULL);
        CHECK(validator_validate(source, &diagnostic));
        CHECK(fclose(source) == 0);
    }
}

static void enumerate(TestRunner *runner)
{
    test_case(runner, "", "validator.function_syntax", run, 0);
}

const struct TestSuite test_suite = {enumerate, 1};
