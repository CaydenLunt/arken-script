#include "../test_runner.h"
#include "../../compiler/frontend/parser/parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static void check_span(const char *name, struct source_span span, uint32_t source_id, size_t start,
                       size_t end, size_t line, size_t column)
{
    CHECK(span.source_id == source_id);
    CHECK(span.start.offset == start && span.end.offset == end);
    CHECK(span.start.line == line && span.start.column == column);
    CHECK(span.end.line == line && span.end.column == column + end - start);
}

static const struct
{
    const char *name;
    const char *input;
    const char *spelling;
    enum ast_kind kind;
    enum token_type next;
    size_t next_offset;
} leaves[] = {
    {"identifier", "alpha/*x*/+", "alpha", AST_IDENTIFIER, TOKEN_PLUS, 10},
    {"integer", "18446744073709551616,", "18446744073709551616", AST_INTEGER, TOKEN_COMMA, 20},
    {"float", "12.50e-2", "12.50e-2", AST_FLOAT, TOKEN_EOF, 8},
    {"string", "\"a\\\"b\\n\" ,", "\"a\\\"b\\n\"", AST_STRING, TOKEN_COMMA, 9},
    {"character", "'\\n'", "'\\n'", AST_CHARACTER, TOKEN_EOF, 4},
    {"true", "true // end", "true", AST_TRUE, TOKEN_EOF, 11},
    {"false", "false+1", "false", AST_FALSE, TOKEN_PLUS, 5},
};

static void run_leaf(size_t index, const char *name, const char *fixture)
{
    /* Arrange */
    (void)fixture;
    struct parser parser = {0};
    struct ast tree;
    ast_init(&tree);
    const char *input = leaves[index].input;
    size_t length = strlen(leaves[index].spelling);
    parser.lexer = (struct lexer){input, strlen(input), UINT32_MAX, {0, 1, 1}};
    CHECK(parser_advance(&parser) == PARSER_SUCCESS);
    ast_id id = AST_INVALID_ID;

    /* Act */
    enum parser_status status = parser_parse_leaf(&parser, &tree, &id);

    /* Assert */
    CHECK(status == PARSER_SUCCESS && tree.count == 1);
    CHECK(parser_peek(&parser)->type == leaves[index].next);
    CHECK(parser.current_token.span.start.offset == leaves[index].next_offset);
    CHECK(parser.previous_token.span.end.offset == length);
    const struct ast_node *node = ast_get(&tree, id);
    CHECK(node && node->kind == leaves[index].kind);
    check_span(name, node->span, UINT32_MAX, 0, length, 1, 1);
    CHECK(memcmp(input + node->span.start.offset, leaves[index].spelling, length) == 0);
    ast_dispose(&tree);
}

static void storage(size_t index, const char *name, const char *fixture)
{
    /* Arrange */
    (void)index;
    (void)fixture;
    struct ast tree;
    ast_init(&tree);
    ast_dispose(&tree);
    ast_dispose(&tree);
    CHECK(!ast_get(&tree, AST_INVALID_ID) && !ast_get(&tree, 1));
    char first[] = "/*a*/\n  same next";
    char second[] = "/*a*/\n  same next";
    struct parser parser = {0};
    parser.lexer = (struct lexer){first, sizeof first - 1, 0, {0, 1, 1}};
    CHECK(parser_advance(&parser) == PARSER_SUCCESS);
    ast_id original, other = AST_INVALID_ID;
    CHECK(parser_parse_leaf(&parser, &tree, &original) == PARSER_SUCCESS);

    /* Act */
    CHECK(parser_advance(&parser) == PARSER_SUCCESS);
    CHECK(parser.current_token.type == TOKEN_EOF);
    struct lexer lexer = {second, sizeof second - 1, 19, {0, 1, 1}};
    struct token token;
    CHECK(lexer_next_token(&lexer, &token, NULL) == 0);
    size_t capacity = tree.capacity;
    for (size_t i = 0; i < capacity; ++i)
        CHECK(ast_add_leaf(&tree, &token, &other) == AST_SUCCESS);

    /* Assert */
    CHECK(tree.capacity > capacity && original != other);
    CHECK(ast_get(&tree, original) && ast_get(&tree, other));
    check_span(name, ast_get(&tree, original)->span, 0, 8, 12, 2, 3);
    check_span(name, ast_get(&tree, other)->span, 19, 8, 12, 2, 3);
    CHECK(!ast_get(&tree, tree.count + 1));
    ast_dispose(&tree);
    CHECK(!ast_get(&tree, original));
}

static const struct
{
    const char *name;
    const char *input;
    enum parser_status status;
    size_t start, end;
} errors[] = {
    {"empty", "", PARSER_SYNTAX_ERROR, 0, 0},
    {"trivia_eof", "/*x*/", PARSER_SYNTAX_ERROR, 5, 5},
    {"reserved", "class @", PARSER_SYNTAX_ERROR, 0, 5},
    {"keyword", "return", PARSER_SYNTAX_ERROR, 0, 6},
    {"parenthesis", "(x)", PARSER_SYNTAX_ERROR, 0, 1},
    {"minus", "-42", PARSER_SYNTAX_ERROR, 0, 1},
    {"plus", "+42", PARSER_SYNTAX_ERROR, 0, 1},
    {"bad_next", "abc 1e+", PARSER_LEXICAL_ERROR, 4, 7},
};

static void run_error(size_t index, const char *name, const char *fixture)
{
    /* Arrange */
    (void)fixture;
    struct parser parser = {0};
    struct ast tree = {0};
    const char *input = errors[index].input;
    parser.lexer = (struct lexer){input, strlen(input), 21, {0, 1, 1}};
    ast_id id = 99;
    CHECK(parser_parse_leaf(&parser, &tree, &id) == PARSER_INVALID_ARGUMENT);
    CHECK(id == AST_INVALID_ID);
    CHECK(parser_advance(&parser) == PARSER_SUCCESS);
    struct token before = parser.current_token;
    if (errors[index].status == PARSER_SYNTAX_ERROR)
    {
        id = 99;
        CHECK(ast_add_leaf(&tree, &before, &id) == AST_UNSUPPORTED_TOKEN);
        CHECK(id == AST_INVALID_ID && tree.count == 0);
    }
    id = 99;

    /* Act */
    enum parser_status status = parser_parse_leaf(&parser, &tree, &id);

    /* Assert */
    CHECK(status == errors[index].status && id == AST_INVALID_ID);
    CHECK(!tree.count && !ast_get(&tree, 1));
    CHECK(parser.current_token.type == before.type);
    CHECK(parser.lexer.position.offset == before.span.end.offset);
    CHECK(parser_advance(&parser) == status);
    CHECK(parser_parse_leaf(&parser, &tree, &id) == status);
    check_span(name, parser.error_span, 21, errors[index].start, errors[index].end, 1,
               errors[index].start + 1);
    if (status == PARSER_LEXICAL_ERROR)
    {
        CHECK(parser.lexer_diagnostic.kind == LEXER_ERROR_MALFORMED_NUMBER);
        check_span(name, parser.lexer_diagnostic.span, 21, 4, 7, 1, 5);
    }
    ast_dispose(&tree);
}

static void partial_tree(size_t index, const char *name, const char *fixture)
{
    /* Arrange */
    (void)index;
    (void)fixture;
    static const char input[] = "one two\n/*";
    struct parser parser = {0};
    parser.lexer = (struct lexer){input, sizeof input - 1, 12, {0, 1, 1}};
    struct ast tree = {0};
    ast_id first, failed;
    CHECK(parser_advance(&parser) == PARSER_SUCCESS);
    CHECK(parser_parse_leaf(&parser, &tree, &first) == PARSER_SUCCESS);
    CHECK(parser.current_token.span.start.offset == 4);
    failed = first;

    /* Act */
    enum parser_status status = parser_parse_leaf(&parser, &tree, &failed);

    /* Assert */
    CHECK(status == PARSER_LEXICAL_ERROR && failed == AST_INVALID_ID);
    CHECK(parser.lexer_diagnostic.kind == LEXER_ERROR_UNTERMINATED_COMMENT);
    check_span(name, parser.error_span, 12, 8, 10, 2, 1);
    check_span(name, parser.current_token.span, 12, 4, 7, 1, 5);
    CHECK(tree.count == 1 && ast_get(&tree, first) && !ast_get(&tree, first + 1));
    check_span(name, ast_get(&tree, first)->span, 12, 0, 3, 1, 1);
    ast_dispose(&tree);
}

static void enumerate(TestRunner *runner)
{
    size_t i;
    test_case(runner, "ast.", "storage", storage, 0);
    test_case(runner, "parser.", "partial_tree", partial_tree, 0);
    for (i = 0; i < COUNT(leaves); ++i)
        test_case(runner, "parser.leaf_", leaves[i].name, run_leaf, i);
    for (i = 0; i < COUNT(errors); ++i)
        test_case(runner, "parser.reject_", errors[i].name, run_error, i);
    test_case(runner, "parser.advance_", "nul_comment", advance_nul, 0);
    for (i = 0; i < COUNT(parser_peek_cases); ++i)
        test_case(runner, "parser.peek_", parser_peek_cases[i].name, run_peek, i);
    for (i = 0; i < COUNT(parser_advance_cases); ++i)
        test_case(runner, "parser.advance_", parser_advance_cases[i].name, run_advance, i);
    test_case(runner, "parser.advance_", "null_parser", advance_null, 0);
}

const struct TestSuite test_suite = {enumerate, 0};
