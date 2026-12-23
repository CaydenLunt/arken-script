#include "../test_runner.h"
#include "../../compiler/frontend/parser/parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Limit only this executable's AST allocator. The first growth succeeds. */
static size_t attempts;

static void *limited_realloc(void *buffer, size_t bytes)
{
    return ++attempts == 1 ? realloc(buffer, bytes) : NULL;
}

#define realloc limited_realloc
#include "../../compiler/frontend/ast/ast.c"
#undef realloc

static void check(bool condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "%s:%d: AST allocation check failed\n", __FILE__, line);
        exit(EXIT_FAILURE);
    }
}

#define CHECK(condition) check((condition), __LINE__)

static void allocation(size_t index, const char *name, const char *fixture)
{
    /* Arrange */
    (void)index;
    (void)name;
    (void)fixture;
    struct ast tree = {0};
    struct parser parser = {0};
    parser.lexer = (struct lexer){"old new+", 8, 13, {0, 1, 1}};
    CHECK(parser_advance(&parser) == PARSER_SUCCESS);
    ast_id first, id;
    CHECK(parser_parse_leaf(&parser, &tree, &first) == PARSER_SUCCESS);
    while (tree.count < tree.capacity)
        CHECK(ast_add_leaf(&tree, &parser.previous_token, &id) == AST_SUCCESS);
    size_t count = tree.count;
    id = first;

    /* Act */
    enum ast_status direct = ast_add_leaf(&tree, &parser.current_token, &id);
    ast_id parsed = first;
    enum parser_status status = parser_parse_leaf(&parser, &tree, &parsed);

    /* Assert */
    CHECK(attempts == 3 && direct == AST_ALLOCATION_ERROR && id == AST_INVALID_ID);
    CHECK(status == PARSER_ALLOCATION_ERROR && parsed == AST_INVALID_ID);
    CHECK(tree.count == count && tree.capacity == count && !ast_get(&tree, count + 1));
    CHECK(parser.current_token.type == TOKEN_IDENTIFIER && parser.lexer.position.offset == 7);
    CHECK(parser.error_span.source_id == 13 && parser.error_span.start.offset == 4);
    CHECK(parser.error_span.end.offset == 7 && parser_advance(&parser) == status);
    const struct ast_node *node = ast_get(&tree, first);
    CHECK(node && node->kind == AST_IDENTIFIER && node->span.source_id == 13);
    CHECK(node->span.start.offset == 0 && node->span.end.offset == 3);
    ast_dispose(&tree);
    CHECK(!tree.nodes && !tree.count && !tree.capacity);
}

static void parse_failure(size_t index, const char *name, const char *fixture)
{
    /* Arrange */
    (void)name;
    (void)fixture;
    const char *inputs[] = {"old (x)", "old f(a,b)", "old -x", "old a+b*c", "old void f(){}"};
    size_t children[] = {1, 3, 1, 4, 2};
    struct ast tree = {0};
    struct parser p = {0};
    p.lexer = (struct lexer){inputs[index], strlen(inputs[index]), 13, {0, 1, 1}};
    ast_id saved, root;
    CHECK(parser_advance(&p) == PARSER_SUCCESS);
    CHECK(parser_parse_leaf(&p, &tree, &saved) == PARSER_SUCCESS);
    while (tree.count + children[index] < tree.capacity)
        CHECK(ast_add_leaf(&tree, &p.previous_token, &root) == AST_SUCCESS);
    size_t count = tree.count;
    root = saved;

    /* Act */
    enum parser_status status = index == 4 ? parser_parse_source(&p, &tree, &root)
                                           : parser_parse_expression(&p, &tree, &root);

    /* Assert */
    CHECK(status == PARSER_ALLOCATION_ERROR && attempts == 2 && !root);
    CHECK(p.current_token.type == TOKEN_EOF && parser_advance(&p) == status);
    CHECK(p.error_span.start.offset == 4 && p.error_span.end.offset == strlen(inputs[index]));
    CHECK(tree.count == count && !ast_get(&tree, count + 1));
    CHECK(ast_get(&tree, saved)->kind == AST_IDENTIFIER);
    ast_dispose(&tree);
}

static void enumerate(TestRunner *runner)
{
    test_case(runner, "ast.failure_", "group", parse_failure, 0);
    test_case(runner, "ast.failure_", "call", parse_failure, 1);
    test_case(runner, "ast.failure_", "unary", parse_failure, 2);
    test_case(runner, "ast.failure_", "binary", parse_failure, 3);
    test_case(runner, "ast.failure_", "source", parse_failure, 4);
    test_case(runner, "ast.", "allocation_failure", allocation, 0);
}

const struct TestSuite test_suite = {enumerate, 0};
