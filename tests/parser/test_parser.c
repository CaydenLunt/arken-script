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

static struct parser cursor(const char *input)
{
    struct parser p = {0};
    p.lexer = (struct lexer){input, strlen(input), 17, {0, 1, 1}};
    parser_advance(&p);
    return p;
}

static const struct ast_node *expect_node(const char *name, const struct ast *tree, ast_id id,
                                          enum ast_kind kind, size_t start, size_t end)
{
    const struct ast_node *node = ast_get(tree, id);
    CHECK(node && node->kind == kind);
    check_span(name, node->span, 17, start, end, 1, start + 1);
    return node;
}

static void shapes(size_t index, const char *name, const char *fixture)
{
    /* Arrange */
    (void)index;
    (void)fixture;
    struct parser p = cursor("((x)); f(x, y).items[i](z); -f(x).value; g()");
    struct ast tree = {0};
    ast_id roots[4];

    /* Act */
    for (size_t i = 0; i < COUNT(roots); ++i)
    {
        CHECK(parser_parse_expression(&p, &tree, &roots[i]) == PARSER_SUCCESS);
        if (i < 3)
        {
            CHECK(p.current_token.type == TOKEN_SEMICOLON);
            CHECK(parser_advance(&p) == PARSER_SUCCESS);
        }
    }

    /* Assert */
    CHECK(p.current_token.type == TOKEN_EOF);
    const struct ast_node *n = expect_node(name, &tree, roots[0], AST_GROUP, 0, 5);
    n = expect_node(name, &tree, n->inner, AST_GROUP, 1, 4);
    expect_node(name, &tree, n->inner, AST_IDENTIFIER, 2, 3);

    n = expect_node(name, &tree, roots[1], AST_CALL, 7, 26);
    CHECK(!expect_node(name, &tree, n->call.first_argument, AST_IDENTIFIER, 24, 25)->next_argument);
    n = expect_node(name, &tree, n->call.callee, AST_INDEX, 7, 23);
    expect_node(name, &tree, n->index.subscript, AST_IDENTIFIER, 21, 22);
    n = expect_node(name, &tree, n->index.base, AST_MEMBER, 7, 20);
    check_span(name, n->member.name, 17, 15, 20, 1, 16);
    n = expect_node(name, &tree, n->member.base, AST_CALL, 7, 14);
    expect_node(name, &tree, n->call.callee, AST_IDENTIFIER, 7, 8);
    n = expect_node(name, &tree, n->call.first_argument, AST_IDENTIFIER, 9, 10);
    CHECK(!expect_node(name, &tree, n->next_argument, AST_IDENTIFIER, 12, 13)->next_argument);

    n = expect_node(name, &tree, roots[2], AST_UNARY, 28, 39);
    CHECK(n->unary.op.type == TOKEN_MINUS);
    check_span(name, n->unary.op.span, 17, 28, 29, 1, 29);
    n = expect_node(name, &tree, n->unary.operand, AST_MEMBER, 29, 39);
    expect_node(name, &tree, n->member.base, AST_CALL, 29, 33);
    n = expect_node(name, &tree, roots[3], AST_CALL, 41, 44);
    CHECK(!n->call.first_argument);
    ast_dispose(&tree);
}

static void prefixes(size_t index, const char *name, const char *fixture)
{
    /* Arrange */
    (void)fixture;
    const char *inputs[] = {"!-x", "- -x", "+-x"};
    enum token_type ops[] = {TOKEN_NOT, TOKEN_MINUS, TOKEN_PLUS};
    struct parser p = cursor(inputs[index]);
    struct ast tree = {0};
    ast_id root;
    size_t end = strlen(inputs[index]);

    /* Act */
    enum parser_status status = parser_parse_expression(&p, &tree, &root);

    /* Assert */
    CHECK(status == PARSER_SUCCESS && p.current_token.type == TOKEN_EOF);
    const struct ast_node *n = expect_node(name, &tree, root, AST_UNARY, 0, end);
    CHECK(n->unary.op.type == ops[index]);
    n = expect_node(name, &tree, n->unary.operand, AST_UNARY, end - 2, end);
    CHECK(n->unary.op.type == TOKEN_MINUS);
    check_span(name, n->unary.op.span, 17, end - 2, end - 1, 1, end - 1);
    expect_node(name, &tree, n->unary.operand, AST_IDENTIFIER, end - 1, end);
    ast_dispose(&tree);
}

static void many_arguments(size_t index, const char *name, const char *fixture)
{
    /* Arrange */
    (void)index;
    (void)fixture;
    char input[1024] = "f(";
    for (int i = 0; i < 160; ++i)
        strcat(input, i == 159 ? "g(x))" : "g(x),");
    struct parser p = cursor(input);
    struct ast tree = {0};
    ast_id root;

    /* Act */
    enum parser_status status = parser_parse_expression(&p, &tree, &root);

    /* Assert */
    CHECK(status == PARSER_SUCCESS && p.current_token.type == TOKEN_EOF);
    ast_id arg = ast_get(&tree, root)->call.first_argument;
    for (size_t i = 2; i < 802; i += 5)
    {
        const struct ast_node *n = expect_node(name, &tree, arg, AST_CALL, i, i + 4);
        CHECK(!expect_node(name, &tree, n->call.first_argument, AST_IDENTIFIER, i + 2, i + 3)
                   ->next_argument);
        arg = n->next_argument;
    }
    CHECK(!arg);
    ast_dispose(&tree);
}

static const struct
{
    const char *name, *input;
    size_t offset;
    enum parser_status status;
} invalid_expr[] = {
    {"binary_eof", "a +", 3, PARSER_SYNTAX_ERROR},
    {"binary_rhs", "f(a+b,c*)", 8, PARSER_SYNTAX_ERROR},
    {"binary_lex", "a+b+/*", 4, PARSER_LEXICAL_ERROR},
    {"empty", "()", 1, PARSER_SYNTAX_ERROR},
    {"group", "(x", 2, PARSER_SYNTAX_ERROR},
    {"lexical", "(x)/*", 3, PARSER_LEXICAL_ERROR},
    {"member", "x.", 2, PARSER_SYNTAX_ERROR},
    {"index", "x[]", 2, PARSER_SYNTAX_ERROR},
    {"bracket", "x[i", 3, PARSER_SYNTAX_ERROR},
    {"call", "f(x", 3, PARSER_SYNTAX_ERROR},
    {"comma", "f(x,)", 4, PARSER_SYNTAX_ERROR},
    {"later", "f(a,b,c[])", 8, PARSER_SYNTAX_ERROR},
    {"operand", "!", 1, PARSER_SYNTAX_ERROR},
    {"increment", "++x", 0, PARSER_LEXICAL_ERROR},
    {"decrement", "--x", 0, PARSER_LEXICAL_ERROR},
};

static void reject_expression(size_t index, const char *name, const char *fixture)
{
    /* Arrange */
    (void)fixture;
    struct ast tree = {0};
    struct parser old = cursor("a(b)");
    ast_id saved;
    CHECK(parser_parse_expression(&old, &tree, &saved) == PARSER_SUCCESS);
    size_t count = tree.count;
    struct parser p = cursor(invalid_expr[index].input);
    ast_id root = saved;

    /* Act */
    enum parser_status status = parser_parse_expression(&p, &tree, &root);

    /* Assert */
    CHECK(status == invalid_expr[index].status && !root);
    CHECK(parser_advance(&p) == status && parser_parse_expression(&p, &tree, &root) == status);
    CHECK(p.error_span.start.offset == invalid_expr[index].offset && p.error_span.source_id == 17);
    CHECK(tree.count == count && !ast_get(&tree, count + 1));
    const struct ast_node *call = expect_node(name, &tree, saved, AST_CALL, 0, 4);
    CHECK(
        !expect_node(name, &tree, call->call.first_argument, AST_IDENTIFIER, 2, 3)->next_argument);
    ast_dispose(&tree);
}

static void nesting(size_t index, const char *name, const char *fixture)
{
    (void)fixture;
    const char *open[] = {"(", "f(", "a[", "!"};
    const char *close[] = {")", ")", "]", ""};
    for (size_t depth = PARSER_MAX_NESTING; depth <= PARSER_MAX_NESTING + 1; ++depth)
    {
        /* Arrange */
        char input[4 * (PARSER_MAX_NESTING + 1)] = "";
        for (size_t i = 0; i < depth; ++i)
            strcat(input, open[index == 4 ? i % 4 : index]);
        strcat(input, index == 4 ? "x+y*z" : "x");
        for (size_t i = depth; i > 0; --i)
            strcat(input, close[index == 4 ? (i - 1) % 4 : index]);
        struct parser p = cursor(input);
        struct ast tree = {0};
        ast_id root;

        /* Act */
        enum parser_status status = parser_parse_expression(&p, &tree, &root);

        /* Assert */
        if (depth == PARSER_MAX_NESTING)
            CHECK(status == PARSER_SUCCESS && root && p.current_token.type == TOKEN_EOF);
        else
            CHECK(status == PARSER_NESTING_ERROR && !root && !tree.count);
        ast_dispose(&tree);
    }
}

static const struct ast_node *expect_binary(const char *name, const struct ast *tree, ast_id id,
                                            enum token_type op, size_t start, size_t end,
                                            size_t offset, size_t width)
{
    const struct ast_node *n = expect_node(name, tree, id, AST_BINARY, start, end);
    CHECK(n->binary.op.type == op);
    check_span(name, n->binary.op.span, 17, offset, offset + width, 1, offset + 1);
    return n;
}

static void mixed_binary(size_t index, const char *name, const char *fixture)
{
    /* Arrange */
    (void)fixture;
    const char *inputs[] = {"a - b - c;", "a + b * c,", "(a + b) * c)", "a || b && c == d < e]",
                            "-f(x + y)[i % 2]=z"};
    enum token_type stops[] = {TOKEN_SEMICOLON, TOKEN_COMMA, TOKEN_RIGHT_PAREN, TOKEN_RIGHT_BRACKET,
                               TOKEN_ASSIGN};
    struct parser p = cursor(inputs[index]);
    struct ast tree = {0};
    ast_id root;

    /* Act */
    enum parser_status status = parser_parse_expression(&p, &tree, &root);

    /* Assert */
    CHECK(status == PARSER_SUCCESS && p.current_token.type == stops[index]);
    const struct ast_node *n;
    if (index == 0)
    {
        n = expect_binary(name, &tree, root, TOKEN_MINUS, 0, 9, 6, 1);
        expect_node(name, &tree, n->binary.right, AST_IDENTIFIER, 8, 9);
        n = expect_binary(name, &tree, n->binary.left, TOKEN_MINUS, 0, 5, 2, 1);
        expect_node(name, &tree, n->binary.left, AST_IDENTIFIER, 0, 1);
        expect_node(name, &tree, n->binary.right, AST_IDENTIFIER, 4, 5);
    }
    else if (index == 1)
    {
        n = expect_binary(name, &tree, root, TOKEN_PLUS, 0, 9, 2, 1);
        expect_node(name, &tree, n->binary.left, AST_IDENTIFIER, 0, 1);
        n = expect_binary(name, &tree, n->binary.right, TOKEN_STAR, 4, 9, 6, 1);
        expect_node(name, &tree, n->binary.left, AST_IDENTIFIER, 4, 5);
        expect_node(name, &tree, n->binary.right, AST_IDENTIFIER, 8, 9);
    }
    else if (index == 2)
    {
        n = expect_binary(name, &tree, root, TOKEN_STAR, 0, 11, 8, 1);
        expect_node(name, &tree, n->binary.right, AST_IDENTIFIER, 10, 11);
        n = expect_node(name, &tree, n->binary.left, AST_GROUP, 0, 7);
        n = expect_binary(name, &tree, n->inner, TOKEN_PLUS, 1, 6, 3, 1);
        expect_node(name, &tree, n->binary.left, AST_IDENTIFIER, 1, 2);
        expect_node(name, &tree, n->binary.right, AST_IDENTIFIER, 5, 6);
    }
    else if (index == 3)
    {
        enum token_type ops[] = {TOKEN_OR, TOKEN_AND, TOKEN_EQUAL, TOKEN_LESS};
        ast_id id = root;
        for (size_t i = 0; i < COUNT(ops); ++i)
        {
            size_t start = 5 * i;
            n = expect_binary(name, &tree, id, ops[i], start, 20, start + 2, i == 3 ? 1 : 2);
            expect_node(name, &tree, n->binary.left, AST_IDENTIFIER, start, start + 1);
            id = n->binary.right;
        }
        expect_node(name, &tree, id, AST_IDENTIFIER, 19, 20);
    }
    else
    {
        n = expect_node(name, &tree, root, AST_UNARY, 0, 16);
        CHECK(n->unary.op.type == TOKEN_MINUS);
        n = expect_node(name, &tree, n->unary.operand, AST_INDEX, 1, 16);
        const struct ast_node *call = expect_node(name, &tree, n->index.base, AST_CALL, 1, 9);
        expect_node(name, &tree, call->call.callee, AST_IDENTIFIER, 1, 2);
        const struct ast_node *arg =
            expect_binary(name, &tree, call->call.first_argument, TOKEN_PLUS, 3, 8, 5, 1);
        CHECK(!arg->next_argument);
        expect_node(name, &tree, arg->binary.left, AST_IDENTIFIER, 3, 4);
        expect_node(name, &tree, arg->binary.right, AST_IDENTIFIER, 7, 8);
        n = expect_binary(name, &tree, n->index.subscript, TOKEN_PERCENT, 10, 15, 12, 1);
        expect_node(name, &tree, n->binary.left, AST_IDENTIFIER, 10, 11);
        expect_node(name, &tree, n->binary.right, AST_INTEGER, 14, 15);
    }
    ast_dispose(&tree);
}

static void binary_chains(size_t index, const char *name, const char *fixture)
{
    (void)index;
    (void)fixture;
    const struct
    {
        const char *text;
        enum token_type type;
    } ops[] = {{"*", TOKEN_STAR},        {"/", TOKEN_SLASH},      {"%", TOKEN_PERCENT},
               {"+", TOKEN_PLUS},        {"-", TOKEN_MINUS},      {"<", TOKEN_LESS},
               {"<=", TOKEN_LESS_EQUAL}, {">", TOKEN_GREATER},    {">=", TOKEN_GREATER_EQUAL},
               {"==", TOKEN_EQUAL},      {"!=", TOKEN_NOT_EQUAL}, {"&&", TOKEN_AND},
               {"||", TOKEN_OR}};
    for (size_t i = 0; i < COUNT(ops); ++i)
    {
        /* Arrange */
        char input[4096] = "a";
        size_t width = strlen(ops[i].text);
        size_t end = 1;
        for (size_t j = 0; j < 1024; ++j)
        {
            memcpy(input + end, ops[i].text, width);
            end += width;
            input[end++] = 'b';
        }
        input[end] = 0;
        struct parser p = cursor(input);
        struct ast tree = {0};
        ast_id id;

        /* Act */
        enum parser_status status = parser_parse_expression(&p, &tree, &id);

        /* Assert */
        CHECK(status == PARSER_SUCCESS && p.current_token.type == TOKEN_EOF);
        while (end > 1)
        {
            const struct ast_node *n =
                expect_binary(name, &tree, id, ops[i].type, 0, end, end - width - 1, width);
            expect_node(name, &tree, n->binary.right, AST_IDENTIFIER, end - 1, end);
            id = n->binary.left;
            end -= width + 1;
        }
        expect_node(name, &tree, id, AST_IDENTIFIER, 0, 1);
        ast_dispose(&tree);
    }
}

static void link_argument(size_t index, const char *name, const char *fixture)
{
    /* Arrange */
    (void)index;
    (void)fixture;
    struct ast tree = {0};
    struct parser p = cursor("x");
    ast_id first, next;
    CHECK(ast_add_leaf(&tree, &p.current_token, &first) == AST_SUCCESS);
    size_t capacity = tree.capacity;
    do
    {
        CHECK(ast_add_leaf(&tree, &p.current_token, &next) == AST_SUCCESS);
    } while (tree.count <= capacity);
    CHECK(tree.capacity > capacity);

    /* Act */
    enum ast_status bad_tail = ast_link_argument(&tree, 0, next);
    enum ast_status bad_next = ast_link_argument(&tree, first, next + 1);
    enum ast_status self = ast_link_argument(&tree, first, first);

    /* Assert */
    CHECK(bad_tail == AST_INVALID_ARGUMENT && bad_next == AST_INVALID_ARGUMENT);
    CHECK(self == AST_INVALID_ARGUMENT && !ast_get(&tree, first)->next_argument);
    CHECK(ast_link_argument(&tree, first, next) == AST_SUCCESS);
    CHECK(ast_link_argument(&tree, first, 2) == AST_INVALID_ARGUMENT);
    CHECK(ast_link_argument(&tree, next, first) == AST_INVALID_ARGUMENT);
    CHECK(ast_get(&tree, first)->next_argument == next && !ast_get(&tree, next)->next_argument);
    ast_dispose(&tree);
}

/* A caret marks the start of the unexpected token and is removed before lexing. */
static const struct
{
    const char *label, *source;
    size_t width;
} sources[] = {
    {"empty", "", 0},
    {"comments", "/* only */", 0},
    {"types",
     "bool f(int8 a,int16 b,int32 c,int64 d,uint8 e,uint16 f,uint32 g,uint64 h,float32 i,float64 "
     "j,bool k,char l,string m){return true;}",
     0},
    {"branches", "void f(){if(x){}else if(y){while(z){break;}}else{{continue;}}return;}", 0},
    {"clauses",
     "void f(){int8 x; int8 y=2; var z=y; for(;;){} for(x=0;x<3;x=x+1){z=x;} for(var a=1;;f()){} }",
     0},
    {"semantic", "int32 f(){break; continue; 1=2; return;}", 0},
    {"member", "void f(){obj.member();module.symbol;}", 0},
    {"reserved", "void ^class() {}", 5},
    {"missing_close", "void f() {^", 0},
    {"import", "^import x;", 6},
    {"prototype", "void f()^;", 1},
    {"trailing", "void f() {} ^junk", 4},
    {"param", "void f(int8 a,^){ }", 1},
    {"void_param", "void f(^void a){}", 4},
    {"nested", "void f(){int32 g^(){}}", 1},
    {"empty_stmt", "void f(){^;}", 1},
    {"local", "void f(){var x^;}", 1},
    {"multiple", "void f(){int8 x^,y;}", 1},
    {"semicolon", "void f(){\nreturn ^}", 1},
    {"if", "void f(){if(a)^x;}", 1},
    {"else", "void f(){if(a){}else ^x;}", 1},
    {"while", "void f(){while(a)^x;}", 1},
    {"for", "void f(){for(;;)^x;}", 1},
    {"update", "void f(){for(;;^var x=0){}}", 3},
    {"chain", "void f(){a=b^=c;}", 1},
    {"condition", "void f(){if(a^=b){}}", 1},
    {"for_condition", "void f(){for(;a^=b;){}}", 1},
    {"call", "void f(){foo(a^=b);}", 1},
    {"return", "void f(){return a^=b;}", 1},
    {"group", "void f(){var x=(a^=b);}", 1},
    {"index", "void f(){a[b^=c];}", 1},
    {"initializer", "void f(){int8 x=a^=b;}", 1},
    {"init_chain", "void f(){for(a=b^=c;;){}}", 1},
    {"update_chain", "void f(){for(;;a=b^=c){}}", 1},
    {"arrow", "void f(){obj-^>field;}", 1},
    {"recovery", "void bad(){return ^} void good(){}", 1}};

static void source_case(size_t index, const char *name, const char *fixture)
{
    (void)fixture;
    char input[256];
    const char *src = sources[index].source;
    CHECK(strlen(src) < sizeof input);
    memcpy(input, src, strlen(src) + 1);
    char *mark = strchr(input, '^');
    if (mark)
        memmove(mark, mark + 1, strlen(mark));
    const uint32_t ids[] = {7, 42};
    for (size_t k = 0; k < COUNT(ids); ++k)
    {
        struct parser p = {0};
        struct ast tree = {0};
        p.lexer = (struct lexer){input, strlen(input), ids[k], {0, 1, 1}};
        CHECK(parser_advance(&p) == PARSER_SUCCESS);
        ast_id id = 99;
        enum parser_status status = parser_parse_source(&p, &tree, &id);
        if (mark)
        {
            CHECK(status == PARSER_SYNTAX_ERROR && !id && !tree.count);
            size_t offset = (size_t)(mark - input);
            const char *lf = strchr(input, '\n');
            check_span(name, p.error_span, ids[k], offset, offset + sources[index].width,
                       lf ? 2 : 1, lf ? (size_t)(mark - lf) : offset + 1);
            CHECK(parser_advance(&p) == status);
            CHECK(parser_recover_source(&p) == PARSER_SUCCESS && p.recovered);
            CHECK(p.current_token.type == TOKEN_EOF || p.current_token.span.start.offset > offset);
            if (strstr(src, "good"))
            {
                CHECK(p.current_token.type == TOKEN_KW_VOID);
                CHECK(parser_parse_source(&p, &tree, &id) == PARSER_SUCCESS &&
                      ast_get(&tree, id)->first);
            }
        }
        else
        {
            CHECK(status == PARSER_SUCCESS && p.current_token.type == TOKEN_EOF);
            CHECK(ast_get(&tree, id)->kind == AST_SOURCE &&
                  ast_get(&tree, id)->span.end.offset == strlen(input));
        }
        ast_dispose(&tree);
    }
}
static void source_tree(size_t index, const char *name, const char *fixture)
{
    (void)index;
    (void)fixture;
    const char input[] =
        "int32 f(int8 x,bool b){for(int8 i=0;b;i=i+1){if(b){return x;}else{break;}}} void g(){}";
    struct parser p = {0};
    struct ast tree = {0};
    p.lexer = (struct lexer){input, sizeof input - 1, 42, {0, 1, 1}};
    CHECK(parser_advance(&p) == PARSER_SUCCESS);
    ast_id id;
    CHECK(parser_parse_source(&p, &tree, &id) == PARSER_SUCCESS);
    const struct ast_node *fn = ast_get(&tree, ast_get(&tree, id)->first);
    CHECK(fn->kind == AST_FUNCTION &&
          ast_get(&tree, fn->next)->function.type.type == TOKEN_KW_VOID);
    check_span(name, fn->function.name, 42, 6, 7, 1, 7);
    const struct ast_node *param = ast_get(&tree, fn->function.parameters);
    CHECK(param->kind == AST_PARAMETER &&
          ast_get(&tree, param->next)->binding.type.type == TOKEN_KW_BOOL);
    const struct ast_node *loop = ast_get(&tree, ast_get(&tree, fn->function.body)->first);
    CHECK(loop->kind == AST_FOR && ast_get(&tree, loop->control.init)->kind == AST_LOCAL);
    CHECK(ast_get(&tree, loop->control.condition)->kind == AST_IDENTIFIER);
    CHECK(ast_get(&tree, loop->control.update)->simple.right);
    const struct ast_node *branch = ast_get(&tree, ast_get(&tree, loop->control.body)->first);
    CHECK(branch->kind == AST_IF && ast_get(&tree, branch->control.alternative)->kind == AST_BLOCK);
    CHECK(ast_get(&tree, ast_get(&tree, branch->control.body)->first)->kind == AST_RETURN);
    ast_dispose(&tree);
}

static void source_depth(size_t index, const char *name, const char *fixture)
{
    (void)fixture;
    char input[2 * PARSER_MAX_NESTING + 32] = "void f()";
    size_t depth = PARSER_MAX_NESTING + 1 + index;
    memset(input + 8, '{', depth);
    memset(input + 8 + depth, '}', depth);
    struct parser p = {0};
    struct ast tree = {0};
    p.lexer = (struct lexer){input, 8 + 2 * depth, 42, {0, 1, 1}};
    CHECK(parser_advance(&p) == PARSER_SUCCESS);
    ast_id id;
    enum parser_status status = parser_parse_source(&p, &tree, &id);
    if (index)
    {
        CHECK(status == PARSER_NESTING_ERROR && !id && !tree.count);
        check_span(name, p.error_span, 42, 8 + depth - 1, 8 + depth, 1, 8 + depth);
    }
    else
        CHECK(status == PARSER_SUCCESS && id);
    ast_dispose(&tree);
}

static void enumerate(TestRunner *runner)
{
    size_t i;
    for (i = 0; i < COUNT(sources); ++i)
        test_case(runner, "parser.source_", sources[i].label, source_case, i);
    test_case(runner, "parser.source_", "tree", source_tree, 0);
    test_case(runner, "parser.source_", "limit", source_depth, 0);
    test_case(runner, "parser.source_", "too_deep", source_depth, 1);
    const char *mixed[] = {"subtract", "multiply", "group", "logical", "postfix"};
    for (i = 0; i < COUNT(mixed); ++i)
        test_case(runner, "parser.binary_", mixed[i], mixed_binary, i);
    test_case(runner, "parser.binary_", "chains", binary_chains, 0);
    test_case(runner, "ast.", "link_argument", link_argument, 0);
    test_case(runner, "parser.expression_", "shapes", shapes, 0);
    test_case(runner, "parser.expression_", "many_arguments", many_arguments, 0);
    test_case(runner, "parser.expression_", "not_minus", prefixes, 0);
    test_case(runner, "parser.expression_", "separated_minus", prefixes, 1);
    test_case(runner, "parser.expression_", "plus_minus", prefixes, 2);
    const char *levels[] = {"group", "call", "index", "unary", "mixed"};
    for (i = 0; i < COUNT(levels); ++i)
        test_case(runner, "parser.depth_", levels[i], nesting, i);
    for (i = 0; i < COUNT(invalid_expr); ++i)
        test_case(runner, "parser.invalid_", invalid_expr[i].name, reject_expression, i);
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
