#include "ir.h"
#include <stdlib.h>
#include <string.h>
typedef enum token_type Type;
static bool integer(Type t)
{
    return (t >= TOKEN_KW_INT8 && t <= TOKEN_KW_INT64) ||
           (t >= TOKEN_KW_UINT8 && t <= TOKEN_KW_UINT64);
}
static bool floating(Type t)
{
    return t == TOKEN_KW_FLOAT32 || t == TOKEN_KW_FLOAT64;
}
static bool primitive(Type t)
{
    return integer(t) || floating(t) || t == TOKEN_KW_BOOL || t == TOKEN_KW_CHAR ||
           t == TOKEN_KW_STRING;
}
static bool same(struct ir_type a, struct ir_type b)
{
    return a.type == b.type && a.error == b.error;
}
static bool span(const struct ir_module *m, struct source_span s)
{
    return s.source_id == m->source_id && s.start.offset < s.end.offset &&
           s.end.offset <= m->length && s.start.line && s.start.column && s.end.column &&
           s.end.line >= s.start.line;
}
static bool literal(const struct ir_module *m, const struct ir_inst *i, Type type)
{
    struct lexer lexer = {m->source, m->length, m->source_id, i->site.start};
    struct token t;
    if (lexer_next_token(&lexer, &t, NULL) != 0 || t.span.start.offset != i->site.start.offset ||
        t.span.end.offset != i->site.end.offset)
        return false;
    if (i->token && !(i->token == TOKEN_MINUS && t.type == TOKEN_INTEGER))
        return false;
    switch (t.type)
    {
    case TOKEN_INTEGER:
    {
        if (!integer(type))
            return false;
        uint64_t limit = semantic_integer_limit(type, i->token == TOKEN_MINUS);
        uint64_t value = 0;
        for (size_t k = i->site.start.offset; k < i->site.end.offset; ++k)
        {
            unsigned digit = (unsigned)(m->source[k] - '0');
            if (digit > limit || value > (limit - digit) / 10)
                return false;
            value = value * 10 + digit;
        }
        return true;
    }
    case TOKEN_FLOAT:
        return floating(type);
    case TOKEN_CHARACTER:
        return type == TOKEN_KW_CHAR;
    case TOKEN_STRING:
        return type == TOKEN_KW_STRING;
    case TOKEN_KW_TRUE:
    case TOKEN_KW_FALSE:
        return type == TOKEN_KW_BOOL;
    default:
        return false;
    }
}
static struct ir_type get(const struct ir_function *f, size_t id)
{
    return id ? f->slots[id - 1] : (struct ir_type){TOKEN_KW_VOID, 0};
}
static bool operation(const struct ir_inst *i, Type a, Type b, Type dst)
{
    bool checked = i->op == IR_CHECK;
    if (!i->a || !i->dst)
        return false;
    if (!i->b)
    {
        if (i->op == IR_BINARY || a != dst)
            return false;
        if (i->token == TOKEN_NOT)
            return !checked && a == TOKEN_KW_BOOL;
        if (i->token != TOKEN_PLUS && i->token != TOKEN_MINUS)
            return false;
        return (integer(a) || floating(a)) && checked == (integer(a) && i->token == TOKEN_MINUS);
    }
    if (i->op == IR_UNARY || a != b)
        return false;
    switch (i->token)
    {
    case TOKEN_EQUAL:
    case TOKEN_NOT_EQUAL:
        return !checked && dst == TOKEN_KW_BOOL;
    case TOKEN_LESS:
    case TOKEN_LESS_EQUAL:
    case TOKEN_GREATER:
    case TOKEN_GREATER_EQUAL:
        return !checked && dst == TOKEN_KW_BOOL && (integer(a) || floating(a));
    case TOKEN_PERCENT:
        return checked && integer(a) && dst == a;
    case TOKEN_PLUS:
    case TOKEN_MINUS:
    case TOKEN_STAR:
    case TOKEN_SLASH:
        return dst == a && (checked ? integer(a) : floating(a));
    default:
        return false;
    }
}
static bool handler(enum ir_op op)
{
    return op == IR_HANDLE_OK || op == IR_HANDLE_ERROR || op == IR_PROPAGATE;
}

/* A handler may only be entered on the matching tag of its own result. */
static bool edge(const struct ir_function *f, const struct ir_inst *from, size_t id)
{
    if (!id)
        return true;
    const struct ir_block *dest = &f->blocks[id - 1];
    if (!dest->count || !dest->code)
        return false;
    const struct ir_inst *first = dest->code;
    if (!handler(first->op))
        return true;
    return from->op == IR_RESULT && from->a == first->a &&
           (first->op == IR_HANDLE_OK ? id == from->yes : id == from->no);
}

static bool instruction(const struct ir_module *m, const struct ir_function *f,
                        const struct ir_inst *i)
{
    if (!span(m, i->site) || i->dst > f->slot_count || i->a > f->slot_count ||
        i->b > f->slot_count || (i->dst && i->dst <= f->arity) || i->yes > f->count ||
        i->no > f->count)
        return false;
    if (i->op != IR_CALL && (i->callee || i->argc || i->args))
        return false;
    bool op = i->op == IR_CHECK || i->op == IR_BINARY || i->op == IR_UNARY;
    if (!op && (i->b || (i->token && i->op != IR_LITERAL)))
        return false;
    bool fork =
        i->op == IR_BRANCH || i->op == IR_RESULT || i->op == IR_CHECK || i->op == IR_CONVERT;
    if ((i->yes != 0) != (fork || i->op == IR_JUMP) || (i->no != 0) != fork ||
        !edge(f, i, i->yes) || !edge(f, i, i->no))
        return false;
    struct ir_type dst = get(f, i->dst), a = get(f, i->a), b = get(f, i->b);
    if (i->op == IR_CHECK || i->op == IR_CONVERT)
    {
        const struct ir_block *failure = &f->blocks[i->no - 1];
        if (i->yes == i->no || failure->count != 1 || !failure->code ||
            failure->code[0].op != IR_TRAP)
            return false;
    }
    switch (i->op)
    {
    case IR_LITERAL:
        return !i->a && i->dst && !dst.error && literal(m, i, dst.type);
    case IR_WRITE_STDOUT:
        return !i->a && i->dst && !dst.error && dst.type == TOKEN_KW_INT32 &&
               literal(m, i, TOKEN_KW_STRING);
    case IR_COPY:
        return i->a && i->dst && same(a, dst);
    case IR_UNARY:
    case IR_BINARY:
    case IR_CHECK:
        return !a.error && !b.error && !dst.error && operation(i, a.type, b.type, dst.type);
    case IR_CONVERT:
        return !a.error && !dst.error && integer(a.type) && integer(dst.type);
    case IR_CALL:
    {
        if (i->a || !i->callee || i->callee > m->count)
            return false;
        const struct ir_function *target = &m->functions[i->callee - 1];
        if (!same(dst, target->result) || i->argc != target->arity || (i->argc && !i->args))
            return false;
        for (size_t k = 0; k < i->argc; k++)
            if (!i->args[k] || i->args[k] > f->slot_count ||
                !same(get(f, i->args[k]), target->slots[k]))
                return false;
        return true;
    }
    case IR_JUMP:
    case IR_TRAP:
    case IR_UNREACHABLE:
        return !i->a && !i->dst;
    case IR_BRANCH:
        return !i->dst && !a.error && a.type == TOKEN_KW_BOOL;
    case IR_RETURN:
        return !i->dst && !a.error && a.type == f->result.type;
    case IR_DISMISS:
    case IR_HANDLE_OK:
    case IR_HANDLE_ERROR:
        return a.error && !i->dst;
    case IR_PROPAGATE:
        return !i->dst && a.error && a.error == f->result.error;
    case IR_RESULT:
    {
        if (!a.error || dst.error || i->yes == i->no)
            return false;
        const struct ir_block *ok = &f->blocks[i->yes - 1], *err = &f->blocks[i->no - 1];
        if (!ok->count || !err->count || !ok->code || !err->code || err->code[0].a != i->a)
            return false;
        if (err->code[0].op == IR_PROPAGATE)
            return dst.type == a.type;
        return !i->dst && err->code[0].op == IR_HANDLE_ERROR && ok->code[0].op == IR_HANDLE_OK &&
               ok->code[0].a == i->a;
    }
    default:
        return false;
    }
}
static bool reject(struct semantic_error *e, struct source_span site, const char *why)
{
    *e = (struct semantic_error){why, site, site};
    return false;
}

/* Bit zero marks reachability. Merge facts by intersection. Checked
   destinations exist only after the operation's successful edge. */
static bool has(const unsigned char *bits, size_t id)
{
    return (bits[id / 8] & (1u << (id % 8))) != 0;
}
static void define(unsigned char *bits, size_t id)
{
    bits[id / 8] |= (unsigned char)(1u << (id % 8));
}
static bool merge(unsigned char *dest, const unsigned char *src, size_t width)
{
    if (!has(dest, 0))
    {
        memcpy(dest, src, width);
        return true;
    }
    bool changed = false;
    for (size_t i = 0; i < width; i++)
    {
        unsigned char prev = dest[i];
        dest[i] &= src[i];
        if (dest[i] != prev)
            changed = true;
    }
    return changed;
}
static bool flow(const struct ir_function *f, struct semantic_error *e)
{
    size_t width = f->slot_count / 8 + 1;
    unsigned char *entry = calloc(f->count, width), *state = malloc(width);
    bool ok = false;
    if (!entry || !state)
    {
        reject(e, f->name, "out of memory verifying IR");
        goto done;
    }
    for (size_t p = 0; p <= f->arity; p++)
        define(entry, p);
    bool changed;
    do
    {
        changed = false;
        for (size_t j = 0; j < f->count; j++)
        {
            const struct ir_block *bb = &f->blocks[j];
            const unsigned char *in = entry + j * width;
            if (!has(in, 0))
                continue;
            memcpy(state, in, width);
            for (size_t k = 0; k < bb->count; k++)
            {
                const struct ir_inst *i = &bb->code[k];
                if (!has(state, i->a) || !has(state, i->b) || i->op == IR_UNREACHABLE)
                {
                    reject(e, i->site, "undefined IR input or reachable dead end");
                    goto done;
                }
                for (size_t a = 0; a < i->argc; a++)
                    if (!has(state, i->args[a]))
                    {
                        reject(e, i->site, "undefined IR argument");
                        goto done;
                    }
                if (i->no && merge(entry + (i->no - 1) * width, state, width))
                    changed = true;
                if (i->dst)
                    define(state, i->dst);
                if (i->yes && merge(entry + (i->yes - 1) * width, state, width))
                    changed = true;
            }
        }
    } while (changed);
    ok = true;
done:
    free(state);
    free(entry);
    return ok;
}
bool ir_verify(const struct ir_module *m, struct semantic_error *e)
{
    if (!e)
        return false;
    *e = (struct semantic_error){0};
    if (!m || !m->source || (m->count && !m->functions))
    {
        e->message = "invalid IR module";
        return false;
    }
    /* Check every signature before inspecting calls, including forward calls. */
    for (size_t i = 0; i < m->count; i++)
    {
        const struct ir_function *f = &m->functions[i];
        if (!span(m, f->name) || (!primitive(f->result.type) && f->result.type != TOKEN_KW_VOID) ||
            !f->count || !f->blocks || f->count > f->capacity || f->arity > f->slot_count ||
            f->slot_count > f->slot_capacity || (f->slot_count && !f->slots))
            return reject(e, f->name, "invalid IR function");
        for (size_t s = 0; s < f->slot_count; s++)
        {
            struct ir_type t = f->slots[s];
            if ((s < f->arity && t.error) ||
                (!primitive(t.type) && !(t.type == TOKEN_KW_VOID && t.error)))
                return reject(e, f->name, "invalid IR slot type");
        }
    }
    for (size_t i = 0; i < m->count; i++)
    {
        const struct ir_function *f = &m->functions[i];
        for (size_t j = 0; j < f->count; j++)
        {
            const struct ir_block *bb = &f->blocks[j];
            if (!bb->code || !bb->count || bb->count > bb->capacity)
                return reject(e, f->name, "invalid IR block");
            for (size_t k = 0; k < bb->count; k++)
            {
                const struct ir_inst *ins = &bb->code[k];
                if ((ins->op >= IR_JUMP) != (k + 1 == bb->count))
                    return reject(e, ins->site, "invalid IR terminator");
                if ((handler(ins->op) && (!j || k)) || !instruction(m, f, ins))
                    return reject(e, ins->site, "invalid IR instruction");
            }
        }
        if (!flow(f, e))
            return false;
    }
    return true;
}
