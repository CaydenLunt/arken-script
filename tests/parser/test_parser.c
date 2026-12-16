#include "../test_runner.h"
#include "../../compiler/frontend/parser/parser.h"
#include <stdio.h>
#include <stdlib.h>

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define CHECK(c)                                                                                   \
    do                                                                                             \
    {                                                                                              \
        if (!(c))                                                                                  \
        {                                                                                          \
            fprintf(stderr, "%s:%d: %s\n", name, __LINE__, #c);                                    \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

static const struct
{
    const char *name;
    int null_parser;
    enum token_type type;
} parser_peek_cases[] = {
    {"null_parser", 1, TOKEN_UNKNOWN},
    {"identifier", 0, TOKEN_IDENTIFIER},
    {"eof", 0, TOKEN_EOF},
};

static void run_peek(size_t index, const char *name, const char *fixture)
{
    /* Arrange */
    struct parser parser = {0};
    const struct token *token;
    (void)fixture;
    parser.lexer = (struct lexer){"abc", 3, 7, {3, 1, 4}};
    parser.current_token.type = parser_peek_cases[index].type;
    parser.previous_token.type = TOKEN_PLUS;

    /* Act */
    token = parser_peek(parser_peek_cases[index].null_parser ? NULL : &parser);

    /* Assert */
    if (parser_peek_cases[index].null_parser)
    {
        CHECK(token == NULL);
        return;
    }
    CHECK(token == &parser.current_token);
    CHECK(parser_peek(&parser) == token);
    CHECK(token->type == parser_peek_cases[index].type);
    CHECK(parser.previous_token.type == TOKEN_PLUS);
    CHECK(parser.lexer.position.offset == 3);
}

static const unsigned char bytes[] = {'a', 0, 0xFF};

typedef struct
{
    const char *name;
    const char *source;
    size_t length, offset;
    enum parser_status status;
    enum token_type current;
    size_t end;
} AdvanceCase;

static const AdvanceCase parser_advance_cases[] = {
    {"valid_position", "abc", 3, 0, PARSER_SUCCESS, TOKEN_IDENTIFIER, 3},
    {"last_byte", "abc", 3, 2, PARSER_SUCCESS, TOKEN_IDENTIFIER, 3},
    {"end_of_source", "abc", 3, 3, PARSER_SUCCESS, TOKEN_EOF, 3},
    {"out_of_bounds", "abc", 3, (size_t)-1, PARSER_INTERNAL_ERROR, TOKEN_PLUS, (size_t)-1},
    {"empty_source", "", 0, 0, PARSER_SUCCESS, TOKEN_EOF, 0},
    {"null_source", NULL, 1, 0, PARSER_INTERNAL_ERROR, TOKEN_PLUS, 0},
    {"null_before_eof", NULL, 0, 0, PARSER_INTERNAL_ERROR, TOKEN_PLUS, 0},
    {"embedded_zero", (const char *)bytes, 3, 1, PARSER_LEXICAL_ERROR, TOKEN_PLUS, 1},
    {"unsigned_byte", (const char *)bytes, 3, 2, PARSER_LEXICAL_ERROR, TOKEN_PLUS, 2},
};

static void run_advance(size_t index, const char *name, const char *fixture)
{
    /* Arrange */
    const AdvanceCase *test = &parser_advance_cases[index];
    struct parser parser = {0};
    enum parser_status status;
    size_t column = test->offset > test->length ? 1 : test->offset + 1;
    (void)fixture;
    parser.lexer = (struct lexer){test->source, test->length, 7, {test->offset, 1, column}};
    parser.current_token.type = TOKEN_PLUS;
    parser.current_token.value = '+';
    parser.previous_token.type = TOKEN_UNKNOWN;

    /* Act */
    status = parser_advance(&parser);

    /* Assert */
    CHECK(status == test->status);
    CHECK(parser.lexer.position.offset == test->end);
    CHECK(parser_peek(&parser)->type == test->current);
    if (status == PARSER_SUCCESS)
    {
        CHECK(parser.previous_token.type == TOKEN_PLUS && parser.previous_token.value == '+');
        CHECK(parser.current_token.span.source_id == 7);
        CHECK(parser.current_token.span.start.offset == test->offset);
        CHECK(parser.current_token.span.end.offset == test->end);
        CHECK(parser.lexer.position.column == test->end + 1);
    }
    else
    {
        CHECK(parser.previous_token.type == TOKEN_UNKNOWN);
        CHECK(parser.current_token.value == '+');
        CHECK(parser.lexer.position.column == column);
        if (status == PARSER_LEXICAL_ERROR)
        {
            CHECK(parser.lexer_diagnostic.kind == LEXER_ERROR_INVALID_BYTE);
            CHECK(parser.lexer_diagnostic.span.start.offset == test->offset);
        }
    }
}

static void advance_null(size_t index, const char *name, const char *fixture)
{
    (void)index;
    (void)fixture;
    CHECK(parser_advance(NULL) == PARSER_INVALID_ARGUMENT);
}

static void advance_nul(size_t index, const char *name, const char *fixture)
{
    /* Arrange */
    static const char source[] = "a\n/*x\0*/";
    struct parser parser = {0};
    (void)index;
    (void)fixture;
    parser.lexer = (struct lexer){source, sizeof source - 1, 7, {0, 1, 1}};
    CHECK(parser_advance(&parser) == PARSER_SUCCESS);

    /* Act */
    enum parser_status status = parser_advance(&parser);

    /* Assert */
    CHECK(status == PARSER_LEXICAL_ERROR);
    CHECK(parser.current_token.type == TOKEN_IDENTIFIER);
    CHECK(parser.lexer_diagnostic.kind == LEXER_ERROR_INVALID_BYTE);
    CHECK(parser.lexer_diagnostic.span.start.line == 2);
    CHECK(parser.lexer_diagnostic.span.start.column == 4);
    CHECK(parser.lexer_diagnostic.span.end.offset == 6);
}

static void enumerate(TestRunner *runner)
{
    size_t i;
    test_case(runner, "parser.advance_", "nul_comment", advance_nul, 0);
    for (i = 0; i < COUNT(parser_peek_cases); ++i)
        test_case(runner, "parser.peek_", parser_peek_cases[i].name, run_peek, i);
    for (i = 0; i < COUNT(parser_advance_cases); ++i)
        test_case(runner, "parser.advance_", parser_advance_cases[i].name, run_advance, i);
    test_case(runner, "parser.advance_", "null_parser", advance_null, 0);
}

const struct TestSuite test_suite = {enumerate, 0};
