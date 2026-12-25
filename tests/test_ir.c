#include "test_runner.h"
#include "../compiler/frontend/parser/parser.h"
#include "../compiler/ir/ir.h"
#include <stdlib.h>
#include <string.h>
#define CHECK(x)                                                                                   \
    do                                                                                             \
    {                                                                                              \
        if (!(x))                                                                                  \
        {                                                                                          \
            fprintf(stderr, "IR line %d: %s\n", __LINE__, #x);                                     \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

static struct resolve_module parse(const char *src, struct ast *tree)
{
    struct parser p = {0};
    p.lexer = (struct lexer){src, strlen(src), 7, {0, 1, 1}};
    ast_id root;
    CHECK(parser_advance(&p) == PARSER_SUCCESS);
    CHECK(parser_parse_source(&p, tree, &root) == PARSER_SUCCESS);
    return (struct resolve_module){.name = "Test",
                                   .bytes = src,
                                   .tree = tree,
                                   .root = root,
                                   .site = ast_get(tree, root)->span};
}
static struct ir_module lower(const char *source)
{
    struct ast tree = {0};
    struct resolve_module file = parse(source, &tree);
    struct ir_module m = {0};
    struct semantic_error e;
    if (!ir_lower(&m, &file, NULL, SHADOW_OFF, NULL, NULL, &e))
    {
        fprintf(stderr, "lowering failed: %s at %zu\n", e.message ? e.message : "resolution",
                e.site.start.offset);
        exit(1);
    }
    ast_dispose(&tree);
    return m;
}
static void dump_case(size_t index, const char *name, const char *fixture)
{
    (void)name;
    (void)fixture;
    char src[] = "int8 f(){return 1;}";
    struct ir_module m = lower(index ? "int8 id(int8 x){return x;}" : src);
    src[5] = 'z';
    const char *expected =
        index ? "fn f1 id/1 int8\n  v1 int8\nb1\n  return v1 @7:16..25\n"
              : "fn f1 f/0 int8\n  v1 int8\nb1\n  v1 = literal 1 @7:16..17\n  return v1 @7:9..18\n";
    FILE *out = fopen("fixture.ir", "w+b");
    CHECK(out && ir_dump(&m, out));
    rewind(out);
    char buf[512] = {0};
    CHECK(fread(buf, 1, sizeof buf - 1, out) == strlen(expected));
    CHECK(!strcmp(expected, buf));
    CHECK(fclose(out) == 0);
    ir_dispose(&m);
    CHECK(!m.source && !m.count);
}
static void invalid(size_t index, const char *name, const char *fixture)
{
    (void)name;
    (void)fixture;
    struct ir_module m = lower("int8 f(int8 x){return g(x)+1;}int8 g(int8 x){return x;}");
    struct ir_function *f = m.functions;
    struct ir_block *entry = f->blocks;
    struct ir_inst *call = entry->code, *check = &entry->code[2];
    CHECK(call->op == IR_CALL && check->op == IR_CHECK);
    switch (index)
    {
    case 0:
        f->slots[0].type = TOKEN_UNKNOWN;
        break;
    case 1:
        check->op = IR_BINARY;
        break;
    case 2:
        check->a = SIZE_MAX;
        break;
    case 3:
        check->yes = SIZE_MAX;
        break;
    case 4:
        call->callee = 0;
        break;
    case 5:
        call->args[0] = call->dst;
        break;
    case 6:
        m.functions[1].slots[0].type = TOKEN_KW_BOOL;
        break;
    case 7:
        check->no = check->yes;
        break;
    case 8:
        check->site.end.offset = m.length + 1;
        break;
    case 9:
        f->blocks[check->yes - 1].code[0].a = 0;
        break;
    case 10:
        call->args[0] = SIZE_MAX;
        break;
    case 11:
        entry->code[1].op = IR_RETURN;
        break;
    }
    struct semantic_error e;
    CHECK(!ir_verify(&m, &e) && e.message);
    ir_dispose(&m);
}
/* Follow hand-selected edges, recording every call before the next branch.
   No Arken values are executed. Function IDs are in declaration order. */
static void trace(const struct ir_function *f, const char *choices, const char *calls,
                  enum ir_op end)
{
    size_t id = 1;
    for (size_t steps = 0; steps < 100; steps++)
    {
        const struct ir_block *bb = &f->blocks[id - 1];
        for (size_t k = 0; k < bb->count; k++)
        {
            const struct ir_inst *ins = &bb->code[k];
            if (ins->op == IR_CALL)
            {
                CHECK(*calls && ins->callee == (size_t)(*calls - '0'));
                calls++;
            }
        }
        const struct ir_inst *last = &bb->code[bb->count - 1];
        if (!last->yes)
        {
            CHECK(!*choices && !*calls && last->op == end);
            return;
        }
        id = last->yes;
        if (last->no)
        {
            CHECK(*choices);
            if (*choices++ == '0')
                id = last->no;
        }
    }
    CHECK(0);
}
static void branches(size_t i, const char *name, const char *fixture)
{
    (void)i;
    (void)name;
    (void)fixture;
    struct ir_module m = lower("bool a(){return true;}bool b(){return true;}bool c(){return false;}"
                               "bool run(){return a()&&(b()||c());}");
    trace(m.functions + 3, "0", "1", IR_RETURN);
    trace(m.functions + 3, "11", "12", IR_RETURN);
    trace(m.functions + 3, "10", "123", IR_RETURN);
    ir_dispose(&m);
    m = lower("bool a(){return true;}bool b(){return true;}"
              "bool run(){return false&&a()||b();}");
    trace(m.functions + 2, "0", "2", IR_RETURN);
    ir_dispose(&m);
}
static void loops(size_t i, const char *name, const char *fixture)
{
    (void)i;
    (void)name;
    (void)fixture;
    struct ir_module m =
        lower("bool outer(){return true;}bool inner(){return true;}bool skip(){return true;}"
              "void update(){}void mark(){}void run(){for(;outer();update()){"
              "while(inner()){if(skip()){continue;}break;}if(skip()){continue;}mark();break;}}");
    /* Outer true, inner true, continue inner, inner true, break inner,
       continue outer through update, outer false. */
    trace(m.functions + 5, "1111010", "12323341", IR_RETURN);
    trace(m.functions + 5, "100", "1235", IR_RETURN);
    trace(m.functions + 5, "0", "1", IR_RETURN);
    ir_dispose(&m);
}
static void order(size_t i, const char *name, const char *fixture)
{
    (void)i;
    (void)name;
    (void)fixture;
    struct ir_module m =
        lower("int8 a(){return 1;}int8 b(){return 2;}int8 c(int8 x,int8 y){return x;}"
              "int8 run(){return c(a(),b())/a()+b();}");
    trace(m.functions + 3, "11", "12312", IR_RETURN);
    trace(m.functions + 3, "0", "1231", IR_TRAP);
    trace(m.functions + 3, "10", "12312", IR_TRAP);
    const struct ir_inst *code = m.functions[3].blocks[0].code;
    CHECK(code[2].args[0] == code[0].dst && code[2].args[1] == code[1].dst);
    ir_dispose(&m);
}
static void paths(size_t i, const char *name, const char *fixture)
{
    (void)i;
    (void)name;
    (void)fixture;
    struct ir_module m = lower("int8 f(bool b){int8 x;if(b){x=-128;}else{return 0;}return x;}"
                               "void g(){var t=true;if(t){var s=\"a\\0b\";}else{g();}}"
                               "int8 h(){if(true){return 1;}}"
                               "bool j(){bool b;return false&&b;}"
                               "float32 k(float32 x){return x+1.5;}");
    trace(m.functions, "1", "", IR_RETURN);
    trace(m.functions, "0", "", IR_RETURN);
    trace(m.functions + 2, "", "", IR_RETURN);
    trace(m.functions + 3, "", "", IR_RETURN);
    struct semantic_error e;
    struct ir_block *arm = &m.functions[0].blocks[1];
    CHECK(arm->code[1].op == IR_COPY);
    arm->code[1].dst = arm->code[1].a;
    CHECK(!ir_verify(&m, &e));
    ir_dispose(&m);
    m = lower("int8 f(){return - /* gap */ 128;}uint64 g(){return 18446744073709551615;}");
    m.functions[0].blocks[0].code[0].token = TOKEN_EOF;
    CHECK(!ir_verify(&m, &e));
    ir_dispose(&m);
}

static void results(size_t index, const char *name, const char *fixture)
{
    (void)name;
    (void)fixture;
    struct ast tree = {0};
    struct resolve_module file =
        parse(index ? "int8 read(){return 1;}void f(){read();}"
                    : "int8 read(){return 1;}int16 f(){var r=read();return r;}",
              &tree);
    struct semantic_info info[64] = {0};
    CHECK(tree.count < 64);
    for (ast_id i = 1; i <= tree.count; i++)
    {
        const struct ast_node *n = ast_get(&tree, i);
        if (n->kind == AST_FUNCTION)
            info[i].error_id = 7;
        if (index && n->kind == AST_CALL)
        {
            info[i].action = index == 1 ? RESULT_INSPECT : RESULT_DISMISS;
            info[i].handles_error = info[i].handles_success = true;
        }
        if (!index && n->kind == AST_RETURN && ast_get(&tree, n->inner)->kind == AST_IDENTIFIER)
        {
            info[n->inner].action = RESULT_PROPAGATE;
            info[n->inner].convert_to = TOKEN_KW_INT16;
        }
    }
    struct ir_module m = {0};
    struct semantic_error e;
    CHECK(ir_lower(&m, &file, info, SHADOW_OFF, NULL, NULL, &e));
    ast_dispose(&tree);
    struct ir_function *f = m.functions + 1;
    if (!index)
    {
        trace(f, "11", "1", IR_RETURN);
        trace(f, "10", "1", IR_TRAP);
        trace(f, "0", "1", IR_PROPAGATE);
        f->result.error = 8;
        CHECK(!ir_verify(&m, &e));
    }
    else if (index == 1)
    {
        trace(f, "1", "1", IR_RETURN);
        trace(f, "0", "1", IR_RETURN);
        CHECK(f->blocks[1].code[0].op == IR_HANDLE_OK &&
              f->blocks[2].code[0].op == IR_HANDLE_ERROR);
    }
    else
    {
        trace(f, "", "1", IR_RETURN);
        CHECK(f->blocks[0].code[1].op == IR_DISMISS);
    }
    ir_dispose(&m);
}
static void rejected(size_t index, const char *name, const char *fixture)
{
    (void)index;
    (void)name;
    (void)fixture;
    struct ast tree = {0};
    struct resolve_module file = parse("int8 f(){return true;}", &tree);
    struct ir_module m = {0};
    struct semantic_error e;
    CHECK(!ir_lower(&m, &file, NULL, SHADOW_OFF, NULL, NULL, &e));
    CHECK(e.message && e.site.start.offset == 16 && !m.source && !m.functions && !m.count);
    ast_dispose(&tree);
}
static void enumerate(TestRunner *r)
{
    const char *bad[] = {"type",      "terminator", "slot", "target", "callee",   "undefined",
                         "signature", "trap",       "span", "return", "argument", "early_end"};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++)
        test_case(r, "ir.reject_", bad[i], invalid, i);
    test_case(r, "ir.", "literal_dump", dump_case, 0);
    test_case(r, "ir.", "identity_dump", dump_case, 1);
    test_case(r, "ir.", "short_circuit", branches, 0);
    test_case(r, "ir.", "loops", loops, 0);
    test_case(r, "ir.", "order", order, 0);
    test_case(r, "ir.", "joins", paths, 0);
    test_case(r, "ir.", "propagation", results, 0);
    test_case(r, "ir.", "inspection", results, 1);
    test_case(r, "ir.", "dismissal", results, 2);
    test_case(r, "ir.", "semantic_failure", rejected, 0);
}
const struct TestSuite test_suite = {enumerate, 0};
