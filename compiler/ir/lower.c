#include "ir.h"
#include <stdlib.h>
#include <string.h>

struct builder
{
    const struct ast *tree;
    const struct semantic_info *info;
    struct semantic_fact *facts;
    size_t *bindings;
    struct ir_module *module;
    struct ir_function *fn;
    size_t current;
    struct semantic_error *error;
};
struct loop
{
    size_t stop, next;
};
static const struct ast_node *node(struct builder *b, ast_id id)
{
    return ast_get(b->tree, id);
}
static struct semantic_info meta(struct builder *b, ast_id id)
{
    return b->info ? b->info[id] : (struct semantic_info){0};
}
static void fail(struct builder *b, struct source_span site, const char *message)
{
    if (!b->error->message)
        *b->error = (struct semantic_error){message, site, site};
}
static void *reserve(void *data, size_t count, size_t *capacity, size_t width)
{
    if (count < *capacity)
        return data;
    if (*capacity > SIZE_MAX / 2)
        return NULL;
    size_t next = *capacity ? *capacity * 2 : 4;
    if (next > SIZE_MAX / width)
        return NULL;
    void *grown = realloc(data, next * width);
    if (grown)
        *capacity = next;
    return grown;
}
static size_t block(struct builder *b)
{
    struct ir_function *f = b->fn;
    struct ir_block *p = reserve(f->blocks, f->count, &f->capacity, sizeof *p);
    if (!p)
    {
        fail(b, f->name, "out of memory");
        return 0;
    }
    f->blocks = p;
    p[f->count] = (struct ir_block){0};
    return ++f->count;
}
static size_t slot(struct builder *b, struct ir_type type)
{
    if (type.type == TOKEN_KW_VOID && !type.error)
        return 0;
    struct ir_function *f = b->fn;
    struct ir_type *p = reserve(f->slots, f->slot_count, &f->slot_capacity, sizeof *p);
    if (!p)
    {
        fail(b, f->name, "out of memory");
        return 0;
    }
    f->slots = p;
    p[f->slot_count] = type;
    return ++f->slot_count;
}
static struct ir_type type_of(struct builder *b, size_t id)
{
    return id ? b->fn->slots[id - 1] : (struct ir_type){TOKEN_KW_VOID, 0};
}
static void emit(struct builder *b, struct ir_inst ins)
{
    if (b->current && !b->error->message)
    {
        struct ir_block *bb = &b->fn->blocks[b->current - 1];
        struct ir_inst *p = reserve(bb->code, bb->count, &bb->capacity, sizeof *p);
        if (p)
        {
            bb->code = p;
            p[bb->count++] = ins;
            if (ins.op >= IR_JUMP)
                b->current = 0;
            return;
        }
        fail(b, ins.site, "out of memory");
    }
    free(ins.args);
}
static void jump(struct builder *b, size_t to, struct source_span site)
{
    if (b->current)
        emit(b, (struct ir_inst){.op = IR_JUMP, .yes = to, .site = site});
}
static void checked(struct builder *b, struct ir_inst ins)
{
    ins.yes = block(b);
    ins.no = block(b);
    emit(b, ins);
    b->current = ins.no;
    emit(b, (struct ir_inst){.op = IR_TRAP, .site = ins.site});
    b->current = ins.yes;
}
static ast_id inner(struct builder *b, ast_id id)
{
    while (node(b, id)->kind == AST_GROUP)
        id = node(b, id)->inner;
    return id;
}
static size_t binding(struct builder *b, ast_id id)
{
    return b->bindings[b->facts[inner(b, id)].target];
}
static size_t expression(struct builder *b, ast_id id);
static void branch(struct builder *b, ast_id condition, size_t value, size_t yes, size_t no)
{
    const struct ast_node *n = node(b, inner(b, condition));
    if (n->kind == AST_TRUE || n->kind == AST_FALSE)
        jump(b, n->kind == AST_TRUE ? yes : no, n->span);
    else
        emit(b,
             (struct ir_inst){.op = IR_BRANCH, .site = n->span, .a = value, .yes = yes, .no = no});
}
static size_t logical(struct builder *b, const struct ast_node *n)
{
    bool and_op = n->binary.op.type == TOKEN_AND;
    size_t left = expression(b, n->binary.left);
    size_t dst = slot(b, (struct ir_type){TOKEN_KW_BOOL, 0});
    emit(b, (struct ir_inst){.op = IR_COPY, .dst = dst, .a = left, .site = n->span});
    size_t rhs = block(b), join = block(b);
    branch(b, n->binary.left, left, and_op ? rhs : join, and_op ? join : rhs);
    b->current = rhs;
    size_t right = expression(b, n->binary.right);
    emit(b, (struct ir_inst){.op = IR_COPY, .dst = dst, .a = right, .site = n->span});
    jump(b, join, n->span);
    b->current = join;
    return dst;
}
static size_t call(struct builder *b, const struct ast_node *n)
{
    struct ir_inst ins = {.op = IR_CALL, .site = n->span, .callee = binding(b, n->call.callee)};
    const struct ir_function *target = &b->module->functions[ins.callee - 1];
    ins.argc = target->arity;
    if (ins.argc)
    {
        ins.args = calloc(ins.argc, sizeof *ins.args);
        if (!ins.args)
        {
            fail(b, n->span, "out of memory");
            return 0;
        }
    }
    size_t i = 0;
    for (ast_id arg = n->call.first_argument; arg; arg = node(b, arg)->next_argument)
        ins.args[i++] = expression(b, arg);
    ins.dst = slot(b, target->result);
    emit(b, ins);
    return ins.dst;
}
static size_t handle(struct builder *b, size_t value, enum result_action action,
                     struct source_span site)
{
    if (action == RESULT_DISMISS)
    {
        emit(b, (struct ir_inst){.op = IR_DISMISS, .a = value, .site = site});
        return 0;
    }
    struct ir_type result = type_of(b, value);
    size_t ok = block(b), error = block(b);
    size_t dst = action == RESULT_PROPAGATE ? slot(b, (struct ir_type){result.type, 0}) : 0;
    emit(b, (struct ir_inst){
                .op = IR_RESULT, .site = site, .a = value, .dst = dst, .yes = ok, .no = error});
    b->current = error;
    if (action == RESULT_PROPAGATE)
    {
        emit(b, (struct ir_inst){.op = IR_PROPAGATE, .a = value, .site = site});
        b->current = ok;
    }
    else
    {
        size_t join = block(b);
        emit(b, (struct ir_inst){.op = IR_HANDLE_ERROR, .a = value, .site = site});
        jump(b, join, site);
        b->current = ok;
        emit(b, (struct ir_inst){.op = IR_HANDLE_OK, .a = value, .site = site});
        jump(b, join, site);
        b->current = join;
    }
    return dst;
}
static bool integer(enum token_type t)
{
    return (t >= TOKEN_KW_INT8 && t <= TOKEN_KW_INT64) ||
           (t >= TOKEN_KW_UINT8 && t <= TOKEN_KW_UINT64);
}
static size_t expression(struct builder *b, ast_id id)
{
    if (b->error->message)
        return 0;
    const struct ast_node *n = node(b, id);
    struct semantic_info info = meta(b, id);
    struct ir_type type = {b->facts[id].type, 0};
    struct ir_inst ins = {.site = n->span};
    size_t value = 0;
    switch (n->kind)
    {
    case AST_GROUP:
        value = expression(b, n->inner);
        break;
    case AST_IDENTIFIER:
        value = binding(b, id);
        break;
    case AST_CALL:
        if (!b->facts[n->call.callee].target && node(b, n->call.callee)->kind == AST_IDENTIFIER)
        {
            ins.op = IR_WRITE_STDOUT;
            ins.site = node(b, n->call.first_argument)->span;
            value = ins.dst = slot(b, type);
            emit(b, ins);
        }
        else
            value = call(b, n);
        break;
    case AST_BINARY:
        if (n->binary.op.type == TOKEN_AND || n->binary.op.type == TOKEN_OR)
        {
            value = logical(b, n);
            break;
        }
        ins.op = IR_BINARY;
        ins.token = n->binary.op.type;
        ins.a = expression(b, n->binary.left);
        ins.b = expression(b, n->binary.right);
        value = ins.dst = slot(b, type);
        if (integer(type.type))
        {
            ins.op = IR_CHECK;
            checked(b, ins);
        }
        else
            emit(b, ins);
        break;
    case AST_UNARY:
        if (n->unary.op.type == TOKEN_MINUS && node(b, n->unary.operand)->kind == AST_INTEGER &&
            !meta(b, n->unary.operand).convert_to)
        {
            /* The signed minimum is one contextual constant. Keep only the digits
               in its source slice, even with comments between minus and magnitude. */
            ins.op = IR_LITERAL;
            ins.token = TOKEN_MINUS;
            ins.site = node(b, n->unary.operand)->span;
        }
        else
        {
            ins.op = IR_UNARY;
            ins.token = n->unary.op.type;
            ins.a = expression(b, n->unary.operand);
        }
        value = ins.dst = slot(b, type);
        if (ins.op == IR_UNARY && ins.token == TOKEN_MINUS && integer(type.type))
        {
            ins.op = IR_CHECK;
            checked(b, ins);
        }
        else
            emit(b, ins);
        break;
    case AST_INTEGER:
    case AST_FLOAT:
    case AST_STRING:
    case AST_CHARACTER:
    case AST_TRUE:
    case AST_FALSE:
        ins.op = IR_LITERAL;
        value = ins.dst = slot(b, type);
        emit(b, ins);
        break;
    default:
        fail(b, n->span, "unsupported IR expression");
        return 0;
    }
    if (info.action)
        value = handle(b, value, info.action, n->span);
    if (info.convert_to)
    {
        size_t converted = slot(b, (struct ir_type){info.convert_to, 0});
        checked(b,
                (struct ir_inst){.op = IR_CONVERT, .site = n->span, .a = value, .dst = converted});
        value = converted;
    }
    return value;
}

static void statement(struct builder *b, ast_id id, struct loop loop);
static void conditional(struct builder *b, const struct ast_node *n, struct loop loop)
{
    size_t cond = expression(b, n->control.condition);
    size_t yes = block(b), no = block(b), join = block(b);
    branch(b, n->control.condition, cond, yes, no);
    b->current = yes;
    statement(b, n->control.body, loop);
    jump(b, join, n->span);
    b->current = no;
    statement(b, n->control.alternative, loop);
    jump(b, join, n->span);
    b->current = join;
}
static void iteration(struct builder *b, const struct ast_node *n, struct loop parent)
{
    statement(b, n->control.init, parent);
    size_t test = block(b), body = block(b);
    size_t update = n->control.update ? block(b) : test;
    size_t exit_block = block(b);
    jump(b, test, n->span);
    b->current = test;
    if (n->control.condition)
    {
        size_t cond = expression(b, n->control.condition);
        branch(b, n->control.condition, cond, body, exit_block);
    }
    else
        jump(b, body, n->span);
    b->current = body;
    statement(b, n->control.body, (struct loop){exit_block, update});
    jump(b, update, n->span);
    if (n->control.update)
    {
        b->current = update;
        statement(b, n->control.update, parent);
        jump(b, test, n->span);
    }
    b->current = exit_block;
}
static void statement(struct builder *b, ast_id id, struct loop loop)
{
    if (!id || !b->current || b->error->message)
        return;
    const struct ast_node *n = node(b, id);
    struct ir_inst ins = {.site = n->span};
    switch (n->kind)
    {
    case AST_BLOCK:
        for (ast_id s = n->first; s && b->current && !b->error->message; s = node(b, s)->next)
            statement(b, s, loop);
        break;
    case AST_LOCAL:
        b->bindings[id] = slot(b, (struct ir_type){b->facts[id].type, b->facts[id].error_id});
        if (n->binding.initializer)
        {
            ins.op = IR_COPY;
            ins.dst = b->bindings[id];
            ins.a = expression(b, n->binding.initializer);
            emit(b, ins);
        }
        break;
    case AST_SIMPLE:
        if (n->simple.right)
        {
            ins.op = IR_COPY;
            ins.dst = binding(b, n->simple.left);
            ins.a = expression(b, n->simple.right);
            emit(b, ins);
        }
        else
            expression(b, n->simple.left);
        break;
    case AST_IF:
        conditional(b, n, loop);
        break;
    case AST_FOR:
    case AST_WHILE:
        iteration(b, n, loop);
        break;
    case AST_BREAK:
        jump(b, loop.stop, n->span);
        break;
    case AST_CONTINUE:
        jump(b, loop.next, n->span);
        break;
    case AST_RETURN:
        ins.op = IR_RETURN;
        if (n->inner)
            ins.a = expression(b, n->inner);
        emit(b, ins);
        break;
    default:
        fail(b, n->span, "unsupported IR statement");
        break;
    }
}
void ir_dispose(struct ir_module *m)
{
    for (size_t i = 0; i < m->count; i++)
    {
        struct ir_function *f = &m->functions[i];
        for (size_t j = 0; j < f->count; j++)
        {
            struct ir_block *bb = &f->blocks[j];
            for (size_t k = 0; k < bb->count; k++)
                free(bb->code[k].args);
            free(bb->code);
        }
        free(f->slots);
        free(f->blocks);
    }
    free(m->functions);
    free(m->source);
    *m = (struct ir_module){0};
}
static void functions(struct builder *b, ast_id first)
{
    /* Publish every signature before walking bodies so recursion and forward
       calls can refer to stable one-based function IDs. */
    for (ast_id id = first; id && !b->error->message; id = node(b, id)->next)
    {
        const struct ast_node *n = node(b, id);
        b->fn = &b->module->functions[b->module->count++];
        b->bindings[id] = b->module->count;
        b->fn->name = n->function.name;
        b->fn->result = (struct ir_type){n->function.type.type, meta(b, id).error_id};
        for (ast_id p = n->function.parameters; p; p = node(b, p)->next)
        {
            b->bindings[p] = slot(b, (struct ir_type){b->facts[p].type, 0});
            b->fn->arity++;
        }
    }
    for (ast_id id = first; id && !b->error->message; id = node(b, id)->next)
    {
        const struct ast_node *n = node(b, id);
        b->fn = &b->module->functions[b->bindings[id] - 1];
        b->current = block(b);
        statement(b, n->function.body, (struct loop){0});
        if (b->current)
        {
            struct source_span end = node(b, n->function.body)->span;
            end.start = end.end;
            end.start.offset--;
            end.start.column--;
            emit(b, (struct ir_inst){.op = b->fn->result.type == TOKEN_KW_VOID ? IR_RETURN
                                                                               : IR_UNREACHABLE,
                                     .site = end});
        }
    }
}
bool ir_lower(struct ir_module *out, const struct resolve_module *file,
              const struct semantic_info *info, enum shadow_mode shadow, resolve_listener listener,
              void *context, struct semantic_error *error)
{
    if (!out || !error)
        return false;
    *out = (struct ir_module){0};
    *error = (struct semantic_error){0};
    if (!file || !file->tree || file->tree->count == SIZE_MAX)
    {
        error->message = "invalid IR input";
        return false;
    }
    struct builder b = {.tree = file->tree, .info = info, .error = error, .module = out};
    size_t size = b.tree->count + 1;
    b.facts = calloc(size, sizeof *b.facts);
    b.bindings = calloc(size, sizeof *b.bindings);
    bool ok = false;
    if (!b.facts || !b.bindings)
    {
        fail(&b, file->site, "out of memory");
        goto done;
    }
    if (!analyze_semantics(file, info, shadow, listener, context, error, b.facts))
        goto done;
    const struct ast_node *root = node(&b, file->root);
    out->length = root->span.end.offset;
    out->source_id = root->span.source_id;
    out->source = malloc(out->length ? out->length : 1);
    size_t count = 0;
    for (ast_id f = root->first; f; f = node(&b, f)->next)
        count++;
    if (count)
        out->functions = calloc(count, sizeof *out->functions);
    if (!out->source || (count && !out->functions))
    {
        fail(&b, file->site, "out of memory");
        goto done;
    }
    memcpy(out->source, file->bytes, out->length);
    functions(&b, root->first);
    ok = !error->message && ir_verify(out, error);
done:
    free(b.facts);
    free(b.bindings);
    if (!ok)
        ir_dispose(out);
    return ok;
}
