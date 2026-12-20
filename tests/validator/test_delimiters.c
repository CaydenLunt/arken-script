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

#define check(text, code, line, column)                                                            \
    check_bytes(text, sizeof(text) - 1, code, line, column, NULL)
#define CHECK_NUL(text, line, column)                                                              \
    check_bytes(text, sizeof(text) - 1, VALIDATOR_DIAG_LEXICAL, line, column, "unexpected NUL byte")

static void check_bytes(const char *text, size_t length, ValidatorDiagnosticCode code, size_t line,
                        size_t column, const char *message)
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
    bool valid = code == VALIDATOR_DIAG_NONE;
    CHECK(diagnostic.code == code);
    CHECK(result == valid);
    CHECK(diagnostic.line == line && diagnostic.column == column);
    CHECK((diagnostic.message == NULL) == valid);
    if (code != VALIDATOR_DIAG_DELIMITER)
    {
        CHECK(!diagnostic.actual_closer && !diagnostic.expected_closer);
        CHECK(!diagnostic.opening_line && !diagnostic.opening_column);
    }
    if (message != NULL)
        CHECK(strcmp(diagnostic.message, message) == 0);
    CHECK(fclose(source) == 0);
}

static void check_detail(const char *text, size_t line, size_t column, const char *expected)
{
    /* Arrange */
    FILE *source = tmpfile();
    ValidatorDiagnostic diagnostic;
    char buffer[160];
    CHECK(source != NULL);
    CHECK(fputs(text, source) >= 0);
    rewind(source);

    /* Act */
    bool valid = validator_validate_delimiters(source, &diagnostic);
    CHECK(fclose(source) == 0);
    int length = validator_format_diagnostic(&diagnostic, buffer, sizeof(buffer));

    /* Assert */
    CHECK(!valid && diagnostic.code == VALIDATOR_DIAG_DELIMITER);
    CHECK(diagnostic.line == line && diagnostic.column == column);
    CHECK(length == (int)strlen(expected));
    CHECK(strcmp(buffer, expected) == 0);
}

static void run(size_t index, const char *name, const char *fixture)
{
    (void)index;
    (void)name;
    check("{[\r\n/* ) */ \"\\\"]\" // }\r\n  )", VALIDATOR_DIAG_DELIMITER, 3, 3);
    check("(\r\n  [ { } // ]", VALIDATOR_DIAG_DELIMITER, 2, 3);
    check("{[\r\n  /* ]", VALIDATOR_DIAG_LEXICAL, 2, 3);
    check("['\\'' \"\\\"]\"]\r\n}", VALIDATOR_DIAG_DELIMITER, 2, 1);
    check("++['ab' \"\\q]\" /*)*/]//{", VALIDATOR_DIAG_NONE, 0, 0);
    check("(\r\n\"x\\", VALIDATOR_DIAG_LEXICAL, 2, 1);
    check("/*]*/\n[//)", VALIDATOR_DIAG_DELIMITER, 2, 1);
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
    check("\"\\0\" '\\0'", VALIDATOR_DIAG_NONE, 0, 0);
    check_bytes(")\0", 2, VALIDATOR_DIAG_DELIMITER, 1, 1, "unexpected closing delimiter");
    check("", VALIDATOR_DIAG_NONE, 0, 0);
    check("{([])}", VALIDATOR_DIAG_NONE, 0, 0);
    check("a / (b + c); // ([{\n/* } */ \"([{}\" '}'", VALIDATOR_DIAG_NONE, 0, 0);
    check("\"escaped \\\" [\" '\\'' '\\\\'", VALIDATOR_DIAG_NONE, 0, 0);
    check_detail("([)]", 1, 3,
                 "mismatched closing delimiter: got ')', expected ']' for opener at 1:2");
    check_detail("(\r\n  {\n]", 3, 1,
                 "mismatched closing delimiter: got ']', expected '}' for opener at 2:3");
    check_detail("(}", 1, 2,
                 "mismatched closing delimiter: got '}', expected ')' for opener at 1:1");
    check_detail(" ]", 1, 2, "unexpected closing delimiter ']'");
    check_detail("{\n (", 2, 2, "unclosed delimiter: expected ')' for opener at 2:2");
    check("}\n", VALIDATOR_DIAG_DELIMITER, 1, 1);
    check("\n{", VALIDATOR_DIAG_DELIMITER, 2, 1);
    check("(/* open", VALIDATOR_DIAG_LEXICAL, 1, 2);
    check("/* open", VALIDATOR_DIAG_LEXICAL, 1, 1);
    check("\"open", VALIDATOR_DIAG_LEXICAL, 1, 1);
    check("'open", VALIDATOR_DIAG_LEXICAL, 1, 1);
    check("\"line\nbreak\"", VALIDATOR_DIAG_LEXICAL, 1, 1);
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
