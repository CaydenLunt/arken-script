#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include "../test_runner.h"
#include <errno.h>
#include "../../compiler/frontend/validator/validator.h"
#include <stdint.h>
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

static void check_arguments(bool (*validate)(FILE *, ValidatorDiagnostic *))
{
    /* Arrange */
    FILE *source = tmpfile();
    ValidatorDiagnostic diagnostic = {7, 8, "stale", VALIDATOR_DIAG_DELIMITER, ')', ']', 3, 4};
    CHECK(source != NULL);
    CHECK(fputs("void f() {}", source) >= 0);
    rewind(source);

    /* Act */
    bool missing_output = validate(source, NULL);
    long position = ftell(source);
    bool missing_source = validate(NULL, &diagnostic);
    bool missing_both = validate(NULL, NULL);

    /* Assert */
    CHECK(!missing_output && position == 0);
    CHECK(!missing_source && !missing_both);
    CHECK(diagnostic.code == VALIDATOR_DIAG_IO);
    CHECK(diagnostic.line == 1 && diagnostic.column == 1);
    CHECK(diagnostic.message && strcmp(diagnostic.message, "source stream is NULL") == 0);
    CHECK(!diagnostic.actual_closer && !diagnostic.expected_closer);
    CHECK(!diagnostic.opening_line && !diagnostic.opening_column);

    /* Reuse the output after an error. */
    CHECK(validate(source, &diagnostic));
    CHECK(diagnostic.code == VALIDATOR_DIAG_NONE && !diagnostic.message);
    CHECK(!diagnostic.line && !diagnostic.column);
    CHECK(fclose(source) == 0);
}

static void buffering(size_t index, const char *name, const char *fixture)
{
    (void)index;
    (void)name;
    (void)fixture;
    check_arguments(validator_validate);
    check_arguments(validator_validate_delimiters);
    static const size_t lengths[] = {0, 1, 4095, 4096, 4097, 8191, 8192, 8193};
    char identifier[5 + 8192 + 4];
    memcpy(identifier, "void ", 5);
    memset(identifier + 5, 'a', 8192);
    memcpy(identifier + 5 + 8192, "(){}", 4);
    check_bytes(identifier, sizeof identifier, VALIDATOR_DIAG_NONE, 0, 0, NULL);
    check_bytes(identifier, 5 + 8192, VALIDATOR_DIAG_SYNTAX, 1, 8198,
                "expected '(' after function name");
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
    check_failure("(", 1, 1, 2);
    check_failure("/*abc", 5, 1, 6);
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
    check_source("void () {}", VALIDATOR_DIAG_SYNTAX, 1, 6);
    check_source("void f(type) {}", VALIDATOR_DIAG_SYNTAX, 1, 12);
    check_source("void f(type x,) {}", VALIDATOR_DIAG_SYNTAX, 1, 15);
    check_source("void f(type x type y) {}", VALIDATOR_DIAG_SYNTAX, 1, 15);
    check_source("void f[] {}", VALIDATOR_DIAG_SYNTAX, 1, 7);
    check_source("void f() {]}", VALIDATOR_DIAG_SYNTAX, 1, 11);
    check_source("void f() {} }", VALIDATOR_DIAG_SYNTAX, 1, 13);
    check_source("void f() {return 1;}", VALIDATOR_DIAG_SYNTAX, 1, 18);
    check_source("void f() {x;}", VALIDATOR_DIAG_SYNTAX, 1, 11);
    check_source("void f() {\"}\";}", VALIDATOR_DIAG_SYNTAX, 1, 11);
    check_source("void f() {return}", VALIDATOR_DIAG_SYNTAX, 1, 17);
    check_source("void f()", VALIDATOR_DIAG_SYNTAX, 1, 9);
    check_source("void f() {} junk", VALIDATOR_DIAG_SYNTAX, 1, 17);
    check_source("void return() {}", VALIDATOR_DIAG_SYNTAX, 1, 6);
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
    CHECK_NUL("void f() {}\0}", 1, 12);
    {
        FILE *source = fopen(fixture, "rb");
        ValidatorDiagnostic diagnostic;
        CHECK(source != NULL);
        CHECK(validator_validate(source, &diagnostic));
        CHECK(fclose(source) == 0);
    }
}

/* Use a fixed-width generator so the same seed works across C libraries. */
static uint32_t random_word(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *state = x;
}

enum
{
    INPUT_SIZE = 96
};

static void position_at(const char *bytes, size_t offset, size_t *line, size_t *column)
{
    *line = *column = 1;
    for (size_t i = 0; i < offset; ++i)
    {
        if (bytes[i] == '\n')
        {
            ++*line;
            *column = 1;
        }
        else
            ++*column;
    }
}

static bool in_bounds(const char *bytes, const ValidatorDiagnostic *error)
{
    size_t line = 1, start = 0;
    for (size_t i = 0; i <= INPUT_SIZE; ++i)
    {
        if (i == INPUT_SIZE || bytes[i] == '\n')
        {
            if (line == error->line)
                return error->column > 0 && error->column <= i - start + 1;
            ++line;
            start = i + 1;
        }
    }
    return false;
}

static void randomized(size_t structural, const char *name, const char *fixture)
{
    (void)fixture;
    uint32_t state = structural ? 21u : 20u;
    bool (*validate)(FILE *, ValidatorDiagnostic *) =
        structural ? validator_validate_delimiters : validator_validate;
    FILE *source = tmpfile();
    CHECK(source != NULL);
    for (size_t i = 0; i < 100000; ++i)
    {
        /* Arrange. Overwrite the complete fixed-size record to avoid stale tails. */
        char bytes[INPUT_SIZE];
        memset(bytes, ' ', sizeof bytes);
        size_t n = random_word(&state) % 17;
        for (size_t j = 0; j < n; ++j)
            bytes[j] = " \t\r\n"[random_word(&state) % 4];
        const char *message = NULL;
        size_t offset = n;
        ValidatorDiagnosticCode expected = VALIDATOR_DIAG_NONE;
        bool arbitrary = i % 5 == 0;
        if (arbitrary)
        {
            static const char alphabet[] = "a(){}*/\n\r\t\\\"'[];:!+-=0, ";
            for (size_t j = n; j < sizeof bytes; ++j)
                bytes[j] = alphabet[random_word(&state) % sizeof alphabet]; /* Includes NUL. */
        }
        else if (i % 5 == 1)
        {
            offset = random_word(&state) % sizeof bytes;
            bytes[offset] = 0;
            expected = VALIDATOR_DIAG_LEXICAL;
            message = "unexpected NUL byte";
        }
        else if (structural)
        {
            size_t depth = 1 + random_word(&state) % 24;
            static const char hidden[] = "/* } */\"[(\"']'// }\n";
            for (size_t j = 0; j < depth; ++j)
            {
                size_t kind = random_word(&state) % 3;
                bytes[n + j] = "([{"[kind];
                bytes[n + 2 * depth + sizeof hidden - 2 - j] = ")]}"[kind];
            }
            memcpy(bytes + n + depth, hidden, sizeof hidden - 1);
            if (i % 5 == 2)
            {
                offset = n + depth + sizeof hidden - 1;
                bytes[offset] = bytes[offset] == ')' ? ']' : ')';
                expected = VALIDATOR_DIAG_DELIMITER;
                message = "mismatched closing delimiter";
            }
        }
        else
        {
            int count = snprintf(bytes + n, sizeof bytes - n, "void f%u(/*]*/){return;}",
                                 (unsigned)(random_word(&state) % 1000000));
            CHECK(count > 0 && (size_t)count < sizeof bytes - n);
            bytes[n + (size_t)count] = ' ';
            if (i % 5 == 2)
            {
                offset = random_word(&state) % 2 ? n + 5 : n + (size_t)count - 2;
                bytes[offset] = '/';
                expected = VALIDATOR_DIAG_SYNTAX;
                message = "unexpected '/' in function syntax";
            }
            else if (i % 5 == 3)
            {
                offset = n + (size_t)count - 1;
                bytes[offset - 1] = ' ';
                expected = VALIDATOR_DIAG_SYNTAX;
                message = "expected ';' after return";
            }
        }

        /* Act */
        rewind(source);
        CHECK(fwrite(bytes, 1, sizeof bytes, source) == sizeof bytes);
        rewind(source);
        ValidatorDiagnostic a = {0}, b = {0};
        bool first = validate(source, &a);
        rewind(source);
        bool second = validate(source, &b);

        /* Assert determinism and position bounds, including the EOF position. */
        size_t line, column;
        position_at(bytes, offset, &line, &column);
        bool consistent =
            first == second && a.code == b.code && (a.code == VALIDATOR_DIAG_NONE) == first &&
            a.line == b.line && a.column == b.column &&
            (first
                 ? !a.message && !b.message && !a.line && !a.column
                 : a.message && b.message && !strcmp(a.message, b.message) && in_bounds(bytes, &a));
        bool matches = arbitrary || (message ? !first && a.message && !strcmp(message, a.message) &&
                                                   line == a.line && column == a.column
                                             : first);
        if (!consistent || !matches || (!arbitrary && a.code != expected))
        {
            fprintf(stderr, "%s case %zu expected %s, got %s at %zu:%zu, hex:", name, i,
                    arbitrary ? "consistent result"
                    : message ? message
                              : "success",
                    a.message ? a.message : "success", a.line, a.column);
            for (size_t j = 0; j < sizeof bytes; ++j)
                fprintf(stderr, " %02x", (unsigned char)bytes[j]);
            fputc('\n', stderr);
            exit(EXIT_FAILURE);
        }
    }
    CHECK(fclose(source) == 0);
}

static void enumerate(TestRunner *runner)
{
    test_case(runner, "", "validator.function_syntax", run, 0);
    test_case(runner, "", "validator.buffering", buffering, 0);
    test_case(runner, "", "validator.random_functions", randomized, 0);
    test_case(runner, "", "validator.random_delimiters", randomized, 1);
}

const struct TestSuite test_suite = {enumerate, 1};
