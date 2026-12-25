#include "../test_runner.h"
#include "../../compiler/frontend/parser/parser.h"
#include "../../compiler/frontend/classes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x)                                                                                   \
    do                                                                                             \
    {                                                                                              \
        if (!(x))                                                                                  \
        {                                                                                          \
            fprintf(stderr, "semantic line %d: %s\n", __LINE__, #x);                               \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

struct example
{
    const char *name, *source, *message, *site;
};
#define OK(label, src)                                                                             \
    {                                                                                              \
        label, src, NULL, NULL                                                                     \
    }
#define BAD(label, src, msg, loc)                                                                  \
    {                                                                                              \
        label, src, msg, loc                                                                       \
    }
#define LIMITS(t, min, max, low, high)                                                             \
    OK(#t "_bounds", "void f(){" #t " x=" min "; x=" max ";}"),                                    \
        BAD(#t "_low", "void f(){" #t " x=" low ";}", "integer overflow", low),                    \
        BAD(#t "_high", "void f(){" #t " x=" high ";}", "integer literal out of range", high)

static const struct example examples[] = {
    LIMITS(int8, "-128", "127", "-129", "128"),
    LIMITS(int16, "-32768", "32767", "-32769", "32768"),
    LIMITS(int32, "-2147483648", "2147483647", "-2147483649", "2147483648"),
    LIMITS(int64, "-9223372036854775808", "9223372036854775807", "-9223372036854775809",
           "9223372036854775808"),
    LIMITS(uint8, "0", "255", "-1", "256"),
    LIMITS(uint16, "0", "65535", "-1", "65536"),
    LIMITS(uint32, "0", "4294967295", "-1", "4294967296"),
    LIMITS(uint64, "0", "18446744073709551615", "-1", "18446744073709551616"),
    OK("inference", "void f(){var x=1;int32 y=x;var z=1.5;float64 k=z;var b=true;b=false;}"),
    OK("strings", "void f(){string s=\"a\\0b\";s=\"next\";char c='a';bool b=c=='a';}"),
    OK("arithmetic", "int8 f(int8 y){var x=(1+2)*y;return x%2;}"),
    OK("float", "float32 f(float32 y){return (1.5+y)/2.0;}"),
    OK("comparisons", "bool f(uint8 x){return 255>=x&&!(x<1)||x!=0;}"),
    OK("mutual", "bool f(int8 x){return g(x);}bool g(int8 y){return f(y);}"),
    OK("shadow", "void f(int32 x){{int32 x=x;x=1;}}"),
    OK("both", "int8 f(bool b){int8 x;if(b){x=1;}else{x=2;}return x;}"),
    OK("one_returns", "int8 f(bool b){int8 x;if(b){x=1;}else{return 2;}return x;}"),
    OK("loops", "void f(bool b){int8 x;for(;b;x=x+1){while(b){break;}x=0;continue;}}"),
    OK("break_update", "void f(bool b){int8 x;for(;b;x=x+1){if(b){break;}x=1;}}"),
    OK("initial", "int8 f(){int8 x;for(x=1;;){break;}return x;}"),
    OK("maximum", "uint64 f(){return 18446744073709551615*1;}"),
    OK("short_circuit", "void f(){bool b;false&&b;true||b;}"),
    OK("known_branch", "int8 f(){int8 x;if(true){x=1;}return x;}"),
    OK("nested_calls", "int8 f(int8 x,bool b){return f(f(127,true),b);}"),
    BAD("short_read", "void f(){bool b;true&&b;}", "read before initialization", "b;}"),
    BAD("nested_argument", "void f(int8 x,bool b){f(1,2);}", "type mismatch", "2"),
    BAD("unsigned_subtraction", "uint8 f(){return 0-1;}", "integer overflow", "0-1"),
    BAD("literal_too_long", "uint64 f(){return 9999999999999999999999999999;}",
        "integer literal out of range", "9999"),
    BAD("sum", "int8 f(){return 127+1;}", "integer overflow", "127+1"),
    BAD("product", "uint64 f(){return 18446744073709551615*2;}", "integer overflow",
        "18446744073709551615*2"),
    BAD("division", "int64 f(){return -9223372036854775808/-1;}", "integer overflow",
        "-9223372036854775808/-1"),
    BAD("zero", "int8 f(int8 x){return x/(1-1);}", "integer division by zero", "x/(1-1)"),
    BAD("widen", "int32 f(int8 x){return x;}", "type mismatch", "x;"),
    BAD("mixed", "void f(int8 x,int32 y){var z=x+y;}", "type mismatch", "y;"),
    BAD("mismatch", "void f(){var b=true;b=1;}", "type mismatch", "1"),
    BAD("mod", "void f(){var x=1.5%2.0;}", "expected integer operands", "1.5%"),
    BAD("bool", "void f(){if(1){}}", "type mismatch", "1"),
    BAD("logic", "void f(){true&&3;}", "type mismatch", "3"),
    BAD("comparison", "void f(){true<false;}", "expected numeric operands", "true"),
    BAD("assign", "void f(int8 x){x=1;}", "expected writable local", "x="),
    BAD("string_write", "void f(string s){s[0]='a';}", "expected writable local", "s["),
    BAD("call", "void take(uint8 x){}void f(){take(256);}", "integer literal out of range", "256"),
    BAD("argument", "void take(uint8 x){}void f(){take(false);}", "type mismatch", "false"),
    BAD("arity", "void f(){f(1);}", "wrong argument count", "1"),
    BAD("absent", "void f(int8 x){f();}", "wrong argument count", "f()"),
    BAD("indirect", "void f(int8 x){x();}", "expected direct function call", "x()"),
    BAD("void", "void f(){var x=f();}", "void initializer", "var"),
    BAD("return", "int8 f(){return false;}", "type mismatch", "false"),
    BAD("bare", "int8 f(){return;}", "missing return value", "return"),
    BAD("extra", "void f(){return 1;}", "unexpected return value", "1"),
    BAD("incomplete", "int8 f(bool b){if(b){return 1;}\n}", "missing return", "}"),
    BAD("conservative", "int8 f(){while(true){return 1;}\n}", "missing return", "}"),
    BAD("uninitialized", "int8 f(bool b){int8 x;if(b){x=1;}return x;}",
        "read before initialization", "x;}"),
    BAD("loop_exit", "int8 f(bool b){int8 x;while(b){x=1;break;}return x;}",
        "read before initialization", "x;}"),
    BAD("continue_update", "void f(bool b){int8 x;for(;b;x=x+1){if(b){continue;}x=0;}}",
        "read before initialization", "x+1"),
    BAD("break", "void f(){break;}", "loop exit outside loop", "break"),
    BAD("continue", "void f(){continue;}", "loop exit outside loop", "continue"),
};
static struct resolve_module parse(struct ast *tree, const char *src)
{
    struct parser p = {0};
    p.lexer = (struct lexer){src, strlen(src), 17, {0, 1, 1}};
    ast_id root;
    CHECK(parser_advance(&p) == PARSER_SUCCESS);
    CHECK(parser_parse_source(&p, tree, &root) == PARSER_SUCCESS);
    return (struct resolve_module){.name = "Test",
                                   .bytes = src,
                                   .tree = tree,
                                   .root = root,
                                   .site = ast_get(tree, root)->span};
}
static void source_case(size_t i, const char *name, const char *fixture)
{
    (void)name;
    (void)fixture;
    const struct example *x = &examples[i];
    struct ast tree = {0};
    struct resolve_module m = parse(&tree, x->source);
    struct semantic_error e;
    bool ok = check_semantics(&m, NULL, SHADOW_OFF, NULL, NULL, &e);
    CHECK(ok == (x->message == NULL));
    if (!ok)
    {
        CHECK(e.message && !strcmp(x->message, e.message));
        const char *loc =
            !strcmp(x->site, "}") ? strrchr(x->source, '}') : strstr(x->source, x->site);
        CHECK(loc && e.site.source_id == 17 && e.site.start.offset == (size_t)(loc - x->source));
        CHECK(e.site.end.offset > e.site.start.offset);
    }
    ast_dispose(&tree);
}
static const struct
{
    const char *label, *body;
    size_t caller;
    enum result_action action;
    const char *message;
} results[] = {
    {"propagate", "read();", 1, RESULT_PROPAGATE, NULL},
    {"mismatch", "read();", 2, RESULT_PROPAGATE, "incompatible propagation"},
    {"ignored", "read();", 0, RESULT_NONE, "unhandled result"},
    {"dismiss", "read();", 0, RESULT_DISMISS, NULL},
    {"inspect", "read();", 0, RESULT_INSPECT, NULL},
    {"partial", "read();", 0, RESULT_INSPECT, "incomplete result inspection"},
    {"two_arms", "var r=read();if(b){r;}else{r;}", 0, RESULT_DISMISS, NULL},
    {"lost_arm", "var r=read();if(b){r;}", 0, RESULT_DISMISS, "unhandled result"},
    {"early", "var r=read();if(b){return;}r;", 0, RESULT_DISMISS, "unhandled result"},
    {"twice", "var r=read();r;r;", 0, RESULT_DISMISS, "result already consumed on a path"},
    {"dead_branch", "var r=read();r;if(false){r;}", 0, RESULT_DISMISS, NULL},
    {"after_return", "var r=read();r;return;r;", 0, RESULT_DISMISS, NULL},
    {"skipped_and", "var r=read();r;false&&r==1;", 1, RESULT_PROPAGATE, NULL},
    {"skipped_or", "var r=read();r;true||r==1;", 1, RESULT_PROPAGATE, NULL},
    {"live_and", "var r=read();r;true&&r==1;", 1, RESULT_PROPAGATE,
     "result already consumed on a path"},
    {"skipped_pending", "var r=read();false&&r==1;r;", 1, RESULT_PROPAGATE, NULL},
    {"partial_dead", "var r=read();if(b){r;}if(false){r;}", 0, RESULT_DISMISS, "unhandled result"},
    {"backedge", "var r=read();while(b){r;}", 0, RESULT_DISMISS,
     "result obligation changes across loop"},
    {"break", "while(b){var r=read();break;}", 0, RESULT_DISMISS, "unhandled result"},
    {"payload", "int8 x=read();", 1, RESULT_PROPAGATE, NULL},
    {"for_scope", "for(var r=read();b;){}", 0, RESULT_NONE, "unhandled result"},
    {"stored_propagate", "var r=read();int8 x=r;", 1, RESULT_PROPAGATE, NULL},
    {"continue", "while(b){var r=read();continue;}", 0, RESULT_DISMISS, "unhandled result"},
};
static void result_case(size_t i, const char *name, const char *fixture)
{
    (void)name;
    (void)fixture;
    char src[256];
    snprintf(src, sizeof src, "int8 read(){return 1;}void f(bool b){%s}", results[i].body);
    struct ast tree = {0};
    struct resolve_module m = parse(&tree, src);
    struct semantic_info info[128] = {0};
    CHECK(tree.count < 128);
    for (ast_id j = 1; j <= tree.count; j++)
    {
        const struct ast_node *n = ast_get(&tree, j);
        if (n->kind == AST_FUNCTION)
            info[j].error_id = n->next ? 1 : results[i].caller;
        bool stored = strstr(src, "var r") != NULL;
        if ((!stored && n->kind == AST_CALL) ||
            (stored && n->kind == AST_IDENTIFIER &&
             n->span.end.offset - n->span.start.offset == 1 && src[n->span.start.offset] == 'r'))
        {
            info[j].action = results[i].action;
            info[j].handles_success = true;
            info[j].handles_error = strcmp(results[i].label, "partial") != 0;
        }
    }
    struct semantic_error e;
    bool ok = check_semantics(&m, info, SHADOW_OFF, NULL, NULL, &e);
    CHECK(ok == (results[i].message == NULL));
    if (!ok)
    {
        CHECK(e.message && !strcmp(e.message, results[i].message));
        CHECK(e.site.source_id == 17 && e.related.source_id == 17);
    }
    ast_dispose(&tree);
}

static void result_conversion(size_t i, const char *name, const char *fixture)
{
    (void)i;
    (void)name;
    (void)fixture;
    const char *initializers[] = {"read()", "(read())", "((read()))"};
    for (size_t k = 0; k < sizeof initializers / sizeof *initializers; k++)
    {
        char src[128];
        snprintf(src, sizeof src, "int8 read(){return 1;}void f(){var r=%s;r;}", initializers[k]);
        struct ast tree = {0};
        struct resolve_module m = parse(&tree, src);
        struct semantic_info info[32] = {0};
        CHECK(tree.count < 32);
        ast_id read_fn = ast_get(&tree, m.root)->first;
        info[read_fn].error_id = 1;
        ast_id body = ast_get(&tree, ast_get(&tree, read_fn)->next)->function.body;
        const struct ast_node *local = ast_get(&tree, ast_get(&tree, body)->first);
        info[ast_get(&tree, local->next)->simple.left].action = RESULT_DISMISS;
        struct semantic_error e;
        CHECK(check_semantics(&m, info, SHADOW_OFF, NULL, NULL, &e));

        info[local->binding.initializer].convert_to = TOKEN_KW_INT16;
        CHECK(!check_semantics(&m, info, SHADOW_OFF, NULL, NULL, &e));
        CHECK(e.message && !strcmp(e.message, "unhandled result"));
        const char *call = strstr(strchr(src, '='), "read()");
        CHECK(e.site.source_id == 17 && e.site.start.offset == (size_t)(call - src));
        CHECK(e.site.end.offset == e.site.start.offset + strlen("read()"));
        ast_dispose(&tree);
    }
}

static void conversion(size_t i, const char *name, const char *fixture)
{
    (void)i;
    (void)name;
    (void)fixture;
    const char *limits[][2] = {{"127", "128"},
                               {"32767", "32768"},
                               {"2147483647", "2147483648"},
                               {"9223372036854775807", "9223372036854775808"},
                               {"255", "256"},
                               {"65535", "65536"},
                               {"4294967295", "4294967296"},
                               {"18446744073709551615", "-1"}};
    for (unsigned k = 0; k < 8; k++)
        for (unsigned bad = 0; bad < 2; bad++)
        {
            char src[128];
            snprintf(src, sizeof src, "void f(){var x=%s;}", limits[k][bad]);
            struct ast tree = {0};
            struct resolve_module m = parse(&tree, src);
            struct semantic_info info[32] = {0};
            CHECK(tree.count < 32);
            for (ast_id j = 1; j <= tree.count; j++)
                if (ast_get(&tree, j)->kind == AST_LOCAL)
                {
                    ast_id id = ast_get(&tree, j)->binding.initializer;
                    info[id].convert_from = k == 7 && bad ? TOKEN_KW_INT64 : TOKEN_KW_UINT64;
                    info[id].convert_to =
                        (enum token_type)((k < 4 ? TOKEN_KW_INT8 : TOKEN_KW_UINT8) + k % 4);
                }
            struct semantic_error e;
            bool ok = check_semantics(&m, info, SHADOW_OFF, NULL, NULL, &e);
            CHECK(ok == (!bad));
            if (bad)
                CHECK(e.message && !strcmp(e.message, "conversion out of range"));
            ast_dispose(&tree);
        }
}
static void conversion_pairs(size_t i, const char *name, const char *fixture)
{
    (void)i;
    (void)name;
    (void)fixture;
    const enum token_type types[] = {TOKEN_KW_INT8,   TOKEN_KW_INT16, TOKEN_KW_INT32,
                                     TOKEN_KW_INT64,  TOKEN_KW_UINT8, TOKEN_KW_UINT16,
                                     TOKEN_KW_UINT32, TOKEN_KW_UINT64};
    const char *limits[] = {"127", "32767", "2147483647", "9223372036854775807",
                            "255", "65535", "4294967295", "18446744073709551615"};
    for (size_t from = 0; from < 8; from++)
    {
        char src[128];
        snprintf(src, sizeof src, "void f(){var x=%s;}", limits[from]);
        struct ast tree = {0};
        struct resolve_module m = parse(&tree, src);
        struct semantic_info info[32] = {0};
        CHECK(tree.count < 32);
        for (size_t to = 0; to < 8; to++)
        {
            info[1].convert_from = types[from];
            info[1].convert_to = types[to];
            CHECK(ast_get(&tree, 1)->kind == AST_INTEGER);
            struct semantic_error e;
            bool ok = check_semantics(&m, info, SHADOW_OFF, NULL, NULL, &e);
            bool representable = from % 4 < to % 4 || (from % 4 == to % 4 && (from < 4 || to >= 4));
            CHECK(ok == representable);
            if (!ok)
                CHECK(e.message && !strcmp(e.message, "conversion out of range"));
        }
        ast_dispose(&tree);
    }
}
static void classes(size_t i, const char *name, const char *fixture)
{
    (void)i;
    (void)name;
    (void)fixture;
    struct class_member counter[] = {
        {.name = "count", .site = {.source_id = 2}},
        {.name = "step", .method = true, .public_access = true},
        {.name = "make", .method = true, .is_static = true, .public_access = true}};
    struct class_member pair[] = {
        {.name = "left", .public_access = true, .contained = {"Counter", 1}},
        {.name = "right", .public_access = true, .contained = {"Counter", 1}}};
    struct concrete_class owners[] = {{.key = {"Pair", 0}, .members = pair, .count = 2},
                                      {.key = {"Counter", 1}, .members = counter, .count = 3}};
    struct class_table t = {owners, 2};
    struct semantic_error e;
    struct member_use path[] = {{.name = "left"}, {.name = "step", .site = {.source_id = 3}}};
    CHECK(validate_classes(t, &e));
    CHECK(resolve_member(t, owners[0].key, NULL, false, path, 2, true, &e) == counter + 1);
    CHECK(!resolve_member(t, owners[0].key, NULL, false, path + 1, 1, true, &e) &&
          !strcmp(e.message, "unknown member"));
    CHECK(resolve_member(t, owners[1].key, owners + 1, false, path + 1, 1, true, &e) ==
          counter + 1);
    CHECK(!resolve_member(t, owners[1].key, NULL, false, path + 1, 1, false, &e));
    path[1].name = "count";
    CHECK(!resolve_member(t, owners[0].key, owners, false, path, 2, false, &e) &&
          !strcmp(e.message, "private member"));
    CHECK(e.site.source_id == 3 && e.related.source_id == 2);
    CHECK(resolve_member(t, owners[0].key, owners + 1, false, path, 2, false, &e) == counter);
    path[1].name = "make";
    CHECK(!resolve_member(t, owners[1].key, NULL, false, path + 1, 1, true, &e));
    CHECK(resolve_member(t, owners[1].key, NULL, true, path + 1, 1, true, &e) == counter + 2);
    path[1].name = "right";
    CHECK(check_construction(owners, path, 2, owners->site, &e));
    CHECK(!check_construction(owners, path, 1, owners->site, &e) &&
          !strcmp(e.message, "uninitialized field"));
    path[1].name = "left";
    CHECK(!check_construction(owners, path, 2, owners->site, &e) &&
          !strcmp(e.message, "duplicate field initialization"));
    pair[1].name = "left";
    CHECK(!validate_classes(t, &e) && !strcmp(e.message, "ambiguous member"));
    pair[1].name = "right";
    pair[1].contained.specialization = 2;
    CHECK(!validate_classes(t, &e) && !strcmp(e.message, "unknown specialization"));
    pair[1].contained = owners[0].key;
    CHECK(!validate_classes(t, &e) && !strcmp(e.message, "recursive value field"));
    pair[1].contained = owners[1].key;
    counter[0].contained = owners[0].key;
    CHECK(!validate_classes(t, &e) && !strcmp(e.message, "recursive value field"));
    owners[1].key = owners[0].key;
    CHECK(!validate_classes(t, &e) && !strcmp(e.message, "ambiguous specialization"));
}
static void enumerate(TestRunner *runner)
{
    for (size_t i = 0; i < sizeof examples / sizeof *examples; i++)
        test_case(runner, "semantic.", examples[i].name, source_case, i);
    for (size_t i = 0; i < sizeof results / sizeof *results; i++)
        test_case(runner, "result.", results[i].label, result_case, i);
    test_case(runner, "semantic.", "conversion", conversion, 0);
    test_case(runner, "result.", "conversion", result_conversion, 0);
    test_case(runner, "semantic.", "conversion_pairs", conversion_pairs, 0);
    test_case(runner, "semantic.", "classes", classes, 0);
}
const struct TestSuite test_suite = {enumerate, 0};
