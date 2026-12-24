#include "../test_runner.h"
#include "../../compiler/frontend/parser/parser.h"
#include "../../compiler/frontend/resolver.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#define CHECK(c)                                                                                   \
    do                                                                                             \
    {                                                                                              \
        if (!(c))                                                                                  \
        {                                                                                          \
            fprintf(stderr, "resolver line %d: %s\n", __LINE__, #c);                               \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)
struct event
{
    enum resolve_event kind;
    struct source_span use, related;
};
struct record
{
    struct event events[32];
    size_t size;
};
static void collect(void *ctx, enum resolve_event kind, struct source_span use,
                    struct source_span related)
{
    struct record *log = ctx;
    CHECK(log->size < 32);
    log->events[log->size++] = (struct event){kind, use, related};
}
static struct resolve_module parse(struct ast *tree, const char *bytes, uint32_t id,
                                   const char *module)
{
    struct parser p = {0};
    p.lexer = (struct lexer){bytes, strlen(bytes), id, {0, 1, 1}};
    ast_id root;
    CHECK(parser_advance(&p) == PARSER_SUCCESS);
    CHECK(parser_parse_source(&p, tree, &root) == PARSER_SUCCESS);
    return (struct resolve_module){.name = module,
                                   .site = ast_get(tree, root)->span,
                                   .bytes = bytes,
                                   .tree = tree,
                                   .root = root};
}
static const struct
{
    const char *label, *source;
    enum resolve_event event;
    size_t use, related;
} scopes[] = {{"duplicate", "void f(int8 x){int8 x;}", RESOLVE_DUPLICATE, 20, 12},
              {"parameter", "void f(int8 x,int8 x){}", RESOLVE_DUPLICATE, 19, 12},
              {"unknown", "void f(){x;}", RESOLVE_UNKNOWN, 9, 5},
              {"self", "void f(){var x=x;}", RESOLVE_UNKNOWN, 15, 5},
              {"case", "void f(int8 x){X;}", RESOLVE_UNKNOWN, 15, 5},
              {"expired", "void f(){{int8 x;}x;}", RESOLVE_UNKNOWN, 18, 5},
              {"function", "void f(){} void f(){}", RESOLVE_DUPLICATE, 16, 5},
              {"loop", "void f(){for(var i=0;i;i=i+1){i;}i;}", RESOLVE_UNKNOWN, 33, 5},
              {"forward", "void f(){g();}void g(){f();}", RESOLVED_NAME, 9, 19},
              {"shadow", "void f(int8 x){{int8 x=x;x;}x;}", RESOLVE_SHADOW, 21, 12},
              {"expressions", "void f(int8 x){while(x){if(!x){x.a(x[x]);}else{return x;}}}",
               RESOLVED_NAME, 21, 12}};
static void scope_case(size_t i, const char *name, const char *fixture)
{
    (void)name;
    (void)fixture;
    struct ast tree = {0};
    struct resolve_module m = parse(&tree, scopes[i].source, 7, "Test");
    struct record log = {0};
    enum resolve_status result = resolve_names(&m, 1, SHADOW_WARN, collect, &log);
    enum resolve_event expected = scopes[i].event;
    CHECK(result == ((expected == RESOLVED_NAME || expected == RESOLVE_SHADOW) ? RESOLVE_OK
                                                                               : RESOLVE_FAILED));
    size_t j = 0;
    while (j < log.size && log.events[j].kind != expected)
        j++;
    CHECK(j < log.size);
    CHECK(log.events[j].use.start.offset == scopes[i].use);
    CHECK(log.events[j].related.start.offset == scopes[i].related);
    if (expected == RESOLVE_SHADOW)
    {
        CHECK(log.size == 4 && log.events[0].related.start.offset == 12);
        CHECK(log.events[2].related.start.offset == 21 && log.events[3].related.start.offset == 12);
        CHECK(resolve_names(&m, 1, SHADOW_ERROR, NULL, NULL) == RESOLVE_FAILED);
    }
    ast_dispose(&tree);
}

static const struct
{
    const char *label;
    enum resolve_event expected;
} cases[] = {{"public", RESOLVED_NAME},
             {"reversed", RESOLVED_NAME},
             {"duplicate", RESOLVE_DUPLICATE},
             {"unknown", RESOLVE_UNKNOWN},
             {"private", RESOLVE_PRIVATE},
             {"cycle", RESOLVE_CYCLE},
             {"missing", RESOLVE_UNKNOWN},
             {"qualified_private", RESOLVE_PRIVATE},
             {"module_duplicate", RESOLVE_DUPLICATE},
             {"reserved", RESOLVE_BAD_MODULE},
             {"self", RESOLVE_CYCLE},
             {"bare", RESOLVE_NEEDS_MEMBER},
             {"unknown_member", RESOLVE_UNKNOWN}};
static void module_case(size_t i, const char *name, const char *fixture)
{
    (void)name;
    (void)fixture;
    struct ast a = {0}, b = {0};
    const char *src = "int32 run(){return Math.twice(twice(1));}";
    if (i == 7)
        src = "void run(){Math.helper();}";
    if (i == 11)
        src = "void run(){Math;}";
    if (i == 12)
        src = "void run(){Math.missing();}";
    struct resolve_module files[] = {
        parse(&a, src, 7, "App"),
        parse(&b, "int32 twice(int32 x){return x+x;} void helper(){}", 8, "Lib.Math")};
    ast_id twice = ast_get(&b, files[1].root)->first;
    files[1].exports = &twice;
    files[1].export_count = 1;
    struct resolve_import edges[] = {{"Lib.Math", NULL, {9, {0, 1, 1}, {8, 1, 9}}},
                                     {"Lib.Math", "twice", {9, {9, 2, 1}, {14, 2, 6}}},
                                     {"App", NULL, {10, {0, 1, 1}, {3, 1, 4}}}};
    files[0].imports = edges;
    files[0].import_count = 2;
    switch (i)
    {
    case 1:
    {
        struct resolve_module tmp = files[0];
        files[0] = files[1];
        files[1] = tmp;
        break;
    }
    case 2:
        edges[1].symbol = NULL;
        break;
    case 3:
        edges[1].symbol = "other";
        break;
    case 4:
        edges[1].symbol = "helper";
        break;
    case 5:
        files[1].imports = &edges[2];
        files[1].import_count = 1;
        break;
    case 6:
        edges[0].module = "lib.Math";
        break;
    case 8:
        files[1].name = "App";
        break;
    case 9:
        files[1].name = "Lib.class";
        break;
    case 10:
        edges[0].module = "App";
        break;
    }
    struct record log = {0};
    enum resolve_status status = resolve_names(files, 2, SHADOW_OFF, collect, &log);
    if (cases[i].expected == RESOLVED_NAME)
    {
        CHECK(status == RESOLVE_OK);
        size_t matches = 0;
        for (size_t j = 0; j < log.size; j++)
        {
            struct event e = log.events[j];
            if (e.use.source_id == 7 && e.related.source_id == 8 && e.related.start.offset == 6)
            {
                CHECK(e.use.start.offset == (matches ? 30 : 24) && e.related.end.offset == 11);
                matches++;
            }
        }
        CHECK(matches == 2);
    }
    else
    {
        CHECK(status == RESOLVE_FAILED);
        size_t j = 0;
        while (j < log.size && log.events[j].kind == RESOLVED_NAME)
            j++;
        CHECK(j < log.size);
        struct event e = log.events[j];
        CHECK(e.kind == cases[i].expected);
        if (i == 5)
            CHECK(e.use.source_id == 10 && e.related.source_id == 9 && e.related.end.offset == 8);
        if (i == 2)
            CHECK(e.use.start.offset == 9 && e.related.start.offset == 0);
        if (i == 3 || i == 4)
            CHECK(e.use.source_id == 9 && e.related.source_id == 8);
        if (i == 7 || i == 12)
            CHECK(e.use.source_id == 7 && e.use.start.offset == 16 && e.related.source_id == 8);
        if (i == 7)
            CHECK(e.related.start.offset == 39 && e.related.end.offset == 45);
        if (i == 6 || i == 10)
            CHECK(e.use.source_id == 9 && e.related.source_id == 7);
        if (i == 11)
            CHECK(e.use.source_id == 7 && e.related.source_id == 9);
        if (i == 8)
            CHECK(e.use.source_id == 8 && e.related.source_id == 7);
    }
    ast_dispose(&a);
    ast_dispose(&b);
}
static void collisions(size_t i, const char *name, const char *fixture)
{
    /* Arrange: a and q share a bucket at capacity 16. */
    (void)i;
    (void)name;
    (void)fixture;
    struct ast tree = {0};
    struct resolve_module m = parse(&tree, "void f(int8 a){int8 q;{int8 a=q;a;q;}a;q;}", 7, "App");
    struct record log = {0};

    /* Act */
    enum resolve_status status = resolve_names(&m, 1, SHADOW_OFF, collect, &log);

    /* Assert */
    size_t expected[] = {20, 28, 20, 12, 20};
    CHECK(status == RESOLVE_OK && log.size == 5);
    for (size_t j = 0; j < log.size; ++j)
        CHECK(log.events[j].kind == RESOLVED_NAME &&
              log.events[j].related.start.offset == expected[j]);
    ast_dispose(&tree);
}

static void duplicate_order(size_t i, const char *name, const char *fixture)
{
    /* Arrange */
    (void)i;
    (void)name;
    (void)fixture;
    struct ast trees[3] = {0};
    struct resolve_module files[3];
    for (uint32_t j = 0; j < 3; ++j)
        files[j] = parse(&trees[j], "", j, "Pkg.Shared");
    struct record log = {0};

    /* Act */
    enum resolve_status status = resolve_names(files, 3, SHADOW_OFF, collect, &log);

    /* Assert */
    CHECK(status == RESOLVE_FAILED && log.size == 3);
    for (size_t j = 0; j < 3; ++j)
    {
        CHECK(log.events[j].kind == RESOLVE_DUPLICATE);
        CHECK(log.events[j].use.source_id == (j ? 2u : 1u));
        CHECK(log.events[j].related.source_id == (j == 2 ? 1u : 0u));
        ast_dispose(&trees[j]);
    }
}

static void enumerate(TestRunner *runner)
{
    test_case(runner, "scope.", "collisions", collisions, 0);
    test_case(runner, "module.", "duplicate_order", duplicate_order, 0);
    for (size_t i = 0; i < sizeof scopes / sizeof *scopes; i++)
        test_case(runner, "scope.", scopes[i].label, scope_case, i);
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++)
        test_case(runner, "module.", cases[i].label, module_case, i);
}
const struct TestSuite test_suite = {enumerate, 0};
