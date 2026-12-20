#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include "../test_runner.h"
#include <errno.h>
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

#define check_source(text, code, line, column)                                                     \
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
    bool result = validator_validate(source, &diagnostic);
    /* Assert */
    bool valid = code == VALIDATOR_DIAG_NONE;
    CHECK(diagnostic.code == code);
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

#if defined(__GLIBC__)
/* Non-seekable stream that returns the prefix, then fails instead of EOF. */
typedef struct
{
    const char *data;
    size_t remaining;
    int failures;
} FaultStream;

static ssize_t read_prefix(void *cookie, char *buffer, size_t size)
{
    FaultStream *stream = cookie;
    if (!stream->remaining)
    {
        ++stream->failures;
        errno = EIO;
        return -1;
    }
    if (size > stream->remaining)
        size = stream->remaining;
    memcpy(buffer, stream->data, size);
    stream->data += size;
    stream->remaining -= size;
    return (ssize_t)size;
}

static void check_failure(const char *prefix, size_t length, size_t line, size_t column)
{
    for (int structural = 0; structural < 2; ++structural)
    {
        FaultStream stream = {prefix, length, 0};
        cookie_io_functions_t functions = {.read = read_prefix};
        FILE *source = fopencookie(&stream, "r", functions);
        ValidatorDiagnostic diagnostic;
        CHECK(source != NULL);

        bool valid = structural ? validator_validate_delimiters(source, &diagnostic)
                                : validator_validate(source, &diagnostic);

        CHECK(!valid && diagnostic.message != NULL);
        CHECK(diagnostic.code == VALIDATOR_DIAG_IO);
        CHECK(strcmp(diagnostic.message, "source read failed") == 0);
        CHECK(diagnostic.line == line && diagnostic.column == column);
        CHECK(ferror(source) && stream.failures == 1);
        CHECK(fclose(source) == 0);
    }
}
#endif

static void buffering(size_t index, const char *name, const char *fixture)
{
    (void)index;
    (void)name;
    (void)fixture;
    ValidatorDiagnostic diagnostic;
    CHECK(!validator_validate(NULL, &diagnostic));
    CHECK(diagnostic.code == VALIDATOR_DIAG_IO);
    CHECK(diagnostic.line == 1 && diagnostic.column == 1);
    CHECK(strcmp(diagnostic.message, "source stream is NULL") == 0);
    static const size_t lengths[] = {0, 1, 4095, 4096, 4097, 8191, 8192, 8193};
    char bytes[8193];
    memset(bytes, ' ', sizeof bytes);
    for (size_t i = 0; i < sizeof lengths / sizeof lengths[0]; ++i)
    {
        size_t length = lengths[i];
        check_bytes(bytes, length, VALIDATOR_DIAG_NONE, 0, 0, NULL);
        if (length)
        {
            bytes[length - 1] = 0;
            check_bytes(bytes, length, VALIDATOR_DIAG_LEXICAL, 1, length, "unexpected NUL byte");
            bytes[length - 1] = ' ';
        }
    }
#if defined(__GLIBC__)
    check_failure("", 0, 1, 1);
    check_failure("/*\r\n\tX", 6, 2, 3);
    check_failure("\"abc", 4, 1, 5);
    check_failure("void f(){", 9, 1, 10);
    check_failure("void f(){}", 10, 1, 11);
    check_failure("@\0\n", 3, 2, 1);
    check_failure(bytes, 4096, 1, 4097);
    bytes[4095] = '\n';
    check_failure(bytes, 4103, 2, 8);
#endif
}

static void run(size_t index, const char *name, const char *fixture)
{
    (void)index;
    (void)name;
    check_source("class import(bool while){return/*x*/;}//tail", VALIDATOR_DIAG_NONE, 0, 0);
    check_source("void f(){\r\n//end", VALIDATOR_DIAG_SYNTAX, 2, 6);
    check_bytes("void @", 6, VALIDATOR_DIAG_SYNTAX, 1, 6, "expected function name");
    CHECK_NUL("// x\0y\n", 1, 5);
    CHECK_NUL("/*\nx\0*/", 2, 2);
    CHECK_NUL("/* x\0", 1, 5);
    CHECK_NUL("\0", 1, 1);
    CHECK_NUL("void f() {}\0", 1, 12);
    CHECK_NUL("void\0f() {}", 1, 5);
    CHECK_NUL(" \t\0 ", 1, 3);
    CHECK_NUL("\n\0\0", 2, 1);
    check_source("// \\0", VALIDATOR_DIAG_NONE, 0, 0);
    check_bytes("@\0", 2, VALIDATOR_DIAG_SYNTAX, 1, 1, "expected function return type");
    static const char *invalid[] = {
        "void () {}",    "void f(type) {}",   "void f(type x,) {}", "void f(type x type y) {}",
        "void f[] {}",   "void f() {]}",      "void f() {} }",      "void f() {return 1;}",
        "void f() {x;}", "void f() {\"}\";}", "void f() {return}",  "void f() {",
        "void f()",      "void f() {} junk",  "void return() {}"};
    size_t i;
    check_source("", VALIDATOR_DIAG_NONE, 0, 0);
    check_source("void f() {}", VALIDATOR_DIAG_NONE, 0, 0);
    check_source("type f(type x, Other y) {return;} void g() {}", VALIDATOR_DIAG_NONE, 0, 0);
    check_source("// } (\r\nvoid /* ignored } */ f() { /* ( */ return; }", VALIDATOR_DIAG_NONE, 0,
                 0);
    check_source("void f() {return; return;} // end", VALIDATOR_DIAG_NONE, 0, 0);
    check_source("bool break(char continue,else false,float32 float64,for if,int8 int16,"
                 "int32 int64,string true,uint8 uint16,uint32 uint64,var while,class import){}",
                 VALIDATOR_DIAG_NONE, 0, 0);
    check_source("void return(){}", VALIDATOR_DIAG_SYNTAX, 1, 6);
    check_source("void f(void x){}", VALIDATOR_DIAG_SYNTAX, 1, 8);
    check_source("void f(X return){}", VALIDATOR_DIAG_SYNTAX, 1, 10);
    check_source("void/*x*/f()// /\n{return/**/;}", VALIDATOR_DIAG_NONE, 0, 0);
    const char *slash = "unexpected '/' in function syntax";
    check_bytes("/", 1, VALIDATOR_DIAG_SYNTAX, 1, 1, slash);
    check_bytes("void /", 6, VALIDATOR_DIAG_SYNTAX, 1, 6, slash);
    check_bytes("void f(/", 8, VALIDATOR_DIAG_SYNTAX, 1, 8, slash);
    check_bytes("void f(){\r\n\t/", 13, VALIDATOR_DIAG_SYNTAX, 2, 2, slash);
    check_bytes("void f(){return/;", 17, VALIDATOR_DIAG_SYNTAX, 1, 16, slash);
    check_source("void f() {\nreturn\n}", VALIDATOR_DIAG_SYNTAX, 3, 1);
    check_source("void f() {", VALIDATOR_DIAG_SYNTAX, 1, 11);
    check_source("/* unfinished", VALIDATOR_DIAG_LEXICAL, 1, 1);
    check_source("void f() {}\n@", VALIDATOR_DIAG_SYNTAX, 2, 1);
    check_source("void broken() { return }\n", VALIDATOR_DIAG_SYNTAX, 1, 24);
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
    test_case(runner, "", "validator.buffering", buffering, 0);
}

const struct TestSuite test_suite = {enumerate, 1};
