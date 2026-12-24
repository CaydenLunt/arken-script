#include "../test_runner.h"
#include "../../compiler/frontend/parser/parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check(bool ok, int line)
{
    if (!ok)
    {
        fprintf(stderr, "resolver allocation check failed at line %d\n", line);
        exit(EXIT_FAILURE);
    }
}
#define CHECK(c) check((c), __LINE__)

static size_t attempts, fail_at;
static void *limited_realloc(void *old, size_t bytes)
{
    return ++attempts == fail_at ? NULL : realloc(old, bytes);
}

#define realloc limited_realloc
#include "../../compiler/frontend/resolver.c"
#undef realloc

static size_t targets[2], uses;
static void collect(void *ctx, enum resolve_event event, struct source_span use,
                    struct source_span target)
{
    (void)ctx;
    (void)use;
    CHECK(event == RESOLVED_NAME && uses < 2);
    targets[uses++] = target.start.offset;
}

static void growth(size_t index, const char *name, const char *fixture)
{
    /* Arrange: function, parameter and fourteen locals fill the first buffer. */
    (void)name;
    (void)fixture;
    const char *src = "void f(int8 x){int8 a;int8 b;int8 c;int8 d;int8 e;int8 g;int8 h;"
                      "int8 i;int8 j;int8 k;int8 l;int8 m;int8 n;int8 o;{int8 x;x;}x;}";
    struct parser p = {0};
    p.lexer = (struct lexer){src, strlen(src), 7, {0, 1, 1}};
    struct ast tree = {0};
    struct resolve_module file = {.name = "App", .bytes = src, .tree = &tree};
    CHECK(parser_advance(&p) == PARSER_SUCCESS);
    CHECK(parser_parse_source(&p, &tree, &file.root) == PARSER_SUCCESS);
    attempts = uses = 0;
    fail_at = index;

    /* Act */
    enum resolve_status status = resolve_names(&file, 1, SHADOW_OFF, collect, NULL);

    /* Assert */
    if (index)
        CHECK(status == RESOLVE_NO_MEMORY && attempts == index && !uses);
    else
    {
        CHECK(status == RESOLVE_OK && attempts == 2 && uses == 2);
        CHECK(targets[0] == (size_t)(strstr(src, "x;x;") - src));
        CHECK(targets[1] == 12);
    }
    ast_dispose(&tree);
}

static void enumerate(TestRunner *runner)
{
    test_case(runner, "scope.", "growth_restore", growth, 0);
    test_case(runner, "scope.", "initial_failure", growth, 1);
    test_case(runner, "scope.", "growth_failure", growth, 2);
}
const struct TestSuite test_suite = {enumerate, 0};
