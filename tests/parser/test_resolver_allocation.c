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

static size_t zero_calls, fail_zero;
static void *limited_calloc(size_t count, size_t bytes)
{
    return ++zero_calls == fail_zero ? NULL : calloc(count, bytes);
}

#define calloc limited_calloc
#define realloc limited_realloc
#include "../../compiler/frontend/resolver.c"
#undef realloc
#undef calloc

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

static void index_failure(size_t index, const char *name, const char *fixture)
{
    /* Arrange: qualified lookup builds the member table after file bindings. */
    (void)name;
    (void)fixture;
    const char *src[] = {"void f(){Lib.g();}", "void g(){}"};
    struct ast trees[2] = {0};
    struct resolve_import edge = {.module = "Lib"};
    struct resolve_module files[] = {{.name = "App", .imports = &edge, .import_count = 1},
                                     {.name = "Lib"}};
    for (uint32_t j = 0; j < 2; ++j)
    {
        struct parser p = {0};
        p.lexer = (struct lexer){src[j], strlen(src[j]), j, {0, 1, 1}};
        files[j].bytes = src[j];
        files[j].tree = &trees[j];
        CHECK(parser_advance(&p) == PARSER_SUCCESS);
        CHECK(parser_parse_source(&p, &trees[j], &files[j].root) == PARSER_SUCCESS);
    }
    ast_id fn = ast_get(&trees[1], files[1].root)->first;
    files[1].exports = &fn;
    files[1].export_count = 1;
    fail_at = zero_calls = 0;
    fail_zero = index;

    /* Act */
    enum resolve_status result = resolve_names(files, 2, SHADOW_OFF, NULL, NULL);

    /* Assert */
    CHECK(result == RESOLVE_NO_MEMORY);
    fail_zero = 0;
    CHECK(resolve_names(files, 2, SHADOW_OFF, NULL, NULL) == RESOLVE_OK);
    ast_dispose(&trees[0]);
    ast_dispose(&trees[1]);
}

static void enumerate(TestRunner *runner)
{
    test_case(runner, "module.", "index_failure", index_failure, 1);
    test_case(runner, "scope.", "bucket_failure", index_failure, 3);
    test_case(runner, "module.", "member_failure", index_failure, 4);
    test_case(runner, "scope.", "growth_restore", growth, 0);
    test_case(runner, "scope.", "initial_failure", growth, 1);
    test_case(runner, "scope.", "growth_failure", growth, 2);
}
const struct TestSuite test_suite = {enumerate, 0};
