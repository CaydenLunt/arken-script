#include "semantic.h"
#include <stdlib.h>
#include <string.h>

typedef enum token_type Type;
struct site
{
    size_t offset;
    ast_id id;
};
struct value
{
    Type type;
    bool constant, negative;
    uint64_t magnitude;
};
enum state
{
    EMPTY,
    READY,
    PENDING,
    CONSUMED,
    MAYBE_PENDING
};
struct slot
{
    ast_id target;
    Type type, hint;
    size_t error_id;
    struct source_span origin;
};
struct checker
{
    const struct resolve_module *file;
    const struct semantic_info *info;
    struct semantic_error *error;
    resolve_listener listener;
    void *context;
    struct site *sites;
    size_t count, size;
    struct slot *slots;
    struct semantic_fact *facts;
    unsigned char *state;
    ast_id function;
    bool live;
};
static const struct ast_node *node(struct checker *c, ast_id id)
{
    return ast_get(c->file->tree, id);
}
static struct semantic_info metadata(struct checker *c, ast_id id)
{
    return c->info ? c->info[id] : (struct semantic_info){0};
}
static void fail(struct checker *c, struct source_span site, const char *message)
{
    if (!c->error->message)
        *c->error = (struct semantic_error){message, site, site};
}
static int compare_site(const void *a, const void *b)
{
    size_t x = ((const struct site *)a)->offset, y = ((const struct site *)b)->offset;
    return (x > y) - (x < y);
}
static ast_id find(struct checker *c, struct source_span span)
{
    struct site key = {span.start.offset, 0};
    struct site *s = bsearch(&key, c->sites, c->count, sizeof key, compare_site);
    return s ? s->id : 0;
}
static void bind(void *ctx, enum resolve_event event, struct source_span use,
                 struct source_span target)
{
    struct checker *c = ctx;
    if (event == RESOLVED_NAME)
        c->slots[find(c, use)].target = find(c, target);
    if (c->listener)
        c->listener(c->context, event, use, target);
}
/* integer() uses contiguous ranges and the limit derives width from each offset. */
_Static_assert(TOKEN_KW_INT16 == TOKEN_KW_INT8 + 1 && TOKEN_KW_INT32 == TOKEN_KW_INT8 + 2 &&
                   TOKEN_KW_INT64 == TOKEN_KW_INT8 + 3 && TOKEN_KW_INT64 < TOKEN_KW_UINT8 &&
                   TOKEN_KW_UINT16 == TOKEN_KW_UINT8 + 1 && TOKEN_KW_UINT32 == TOKEN_KW_UINT8 + 2 &&
                   TOKEN_KW_UINT64 == TOKEN_KW_UINT8 + 3,
               "integer token order must match the range checker");
static bool integer(Type t)
{
    return (t >= TOKEN_KW_INT8 && t <= TOKEN_KW_INT64) ||
           (t >= TOKEN_KW_UINT8 && t <= TOKEN_KW_UINT64);
}
static bool floating(Type t)
{
    return t == TOKEN_KW_FLOAT32 || t == TOKEN_KW_FLOAT64;
}
static bool numeric(Type t)
{
    return integer(t) || floating(t);
}
uint64_t semantic_integer_limit(Type type, bool negative)
{
    if (!integer(type))
        return 0;
    bool uns = type >= TOKEN_KW_UINT8;
    unsigned index = (unsigned)type - (unsigned)(uns ? TOKEN_KW_UINT8 : TOKEN_KW_INT8);
    unsigned bits = 8u << index;
    if (uns)
        return negative ? 0 : UINT64_MAX >> (64 - bits);
    uint64_t limit = UINT64_C(1) << (bits - 1);
    return negative ? limit : limit - 1;
}
static bool fits(struct value v)
{
    return v.magnitude <= semantic_integer_limit(v.type, v.negative);
}
/* Sign and magnitude keep the signed minimum and uint64 maximum representable
   without performing potentially overflowing signed host arithmetic. */
static struct value literal(struct checker *c, struct source_span span, Type t, bool negative)
{
    struct value v = {integer(t) ? t : TOKEN_KW_INT32, true, negative, 0};
    for (size_t i = span.start.offset; i < span.end.offset; i++)
    {
        unsigned digit = (unsigned)(c->file->bytes[i] - '0');
        if (v.magnitude > (UINT64_MAX - digit) / 10)
        {
            fail(c, span, "integer literal out of range");
            return v;
        }
        v.magnitude = v.magnitude * 10 + digit;
    }
    if (!v.magnitude)
        v.negative = false;
    return v;
}
static struct value fold(struct checker *c, const struct ast_node *n, struct value a,
                         struct value b)
{
    Type op = n->binary.op.type;
    if ((op == TOKEN_SLASH || op == TOKEN_PERCENT) && b.constant && !b.magnitude)
    {
        fail(c, n->span, "integer division by zero");
        return a;
    }
    if (!a.constant || !b.constant)
        return (struct value){.type = a.type};
    uint64_t x = a.magnitude, y = b.magnitude;
    if (op == TOKEN_PLUS || op == TOKEN_MINUS)
    {
        if (op == TOKEN_MINUS)
            b.negative = !b.negative;
        if (a.negative == b.negative)
        {
            if (x > UINT64_MAX - y)
                fail(c, n->span, "integer overflow");
            else
                a.magnitude = x + y;
        }
        else if (x >= y)
            a.magnitude = x - y;
        else
        {
            a.magnitude = y - x;
            a.negative = b.negative;
        }
    }
    else if (op == TOKEN_STAR)
    {
        if (y && x > UINT64_MAX / y)
            fail(c, n->span, "integer overflow");
        else
            a.magnitude = x * y;
        a.negative = a.negative != b.negative;
    }
    else if (op == TOKEN_SLASH)
    {
        a.magnitude = x / y;
        a.negative = a.negative != b.negative;
    }
    else
        a.magnitude = x % y;
    if (!a.magnitude)
        a.negative = false;
    return a;
}
static ast_id ungroup(struct checker *c, ast_id id)
{
    while (node(c, id)->kind == AST_GROUP)
        id = node(c, id)->inner;
    return id;
}
static ast_id callee(struct checker *c, const struct ast_node *n)
{
    return c->slots[ungroup(c, n->call.callee)].target;
}
static bool comparison(Type op)
{
    return op >= TOKEN_EQUAL && op <= TOKEN_GREATER_EQUAL;
}
/* Cache non-literal constraints so a typed right operand can contextualize
   an entire literal subtree on the left. */
static Type hint(struct checker *c, ast_id id, unsigned depth)
{
    if (depth > 256)
    {
        fail(c, node(c, id)->span, "semantic nesting limit exceeded");
        return TOKEN_EOF;
    }
    struct slot *s = &c->slots[id];
    if (s->hint)
        return s->hint;
    const struct ast_node *n = node(c, id);
    Type t = metadata(c, id).convert_to;
    if (!t)
        switch (n->kind)
        {
        case AST_GROUP:
            t = hint(c, n->inner, depth + 1);
            break;
        case AST_IDENTIFIER:
            t = c->slots[s->target].type;
            break;
        case AST_CALL:
            t = callee(c, n) ? c->slots[callee(c, n)].type : TOKEN_KW_INT32;
            break;
        case AST_UNARY:
            t = n->unary.op.type == TOKEN_NOT ? TOKEN_KW_BOOL
                                              : hint(c, n->unary.operand, depth + 1);
            break;
        case AST_BINARY:
            if (comparison(n->binary.op.type) || n->binary.op.type == TOKEN_AND ||
                n->binary.op.type == TOKEN_OR)
                t = TOKEN_KW_BOOL;
            else
            {
                t = hint(c, n->binary.left, depth + 1);
                if (!t)
                    t = hint(c, n->binary.right, depth + 1);
            }
            break;
        default:
            break;
        }
    s->hint = t;
    return t;
}
static bool pending(struct checker *c, struct source_span exit)
{
    if (c->live && c->info)
        for (size_t i = 1; i < c->size; i++)
            if (c->state[i] == PENDING || c->state[i] == MAYBE_PENDING)
            {
                fail(c, exit, "unhandled result");
                c->error->related = c->slots[i].origin;
                return true;
            }
    return false;
}
static struct value expr(struct checker *c, ast_id id, Type expected, unsigned depth, ast_id store);
static Type call(struct checker *c, const struct ast_node *n, unsigned depth)
{
    ast_id target = callee(c, n);
    if (!target && node(c, n->call.callee)->kind == AST_IDENTIFIER)
    {
        /* Only write_stdout resolves without an AST declaration. */
        ast_id arg = n->call.first_argument;
        if (!arg || node(c, arg)->next_argument || node(c, arg)->kind != AST_STRING)
            fail(c, n->span, "write_stdout expects one string literal");
        return TOKEN_KW_INT32;
    }
    const struct ast_node *fn = node(c, target);
    if (!fn || fn->kind != AST_FUNCTION)
    {
        fail(c, n->span, "expected direct function call");
        return TOKEN_EOF;
    }
    ast_id p = fn->function.parameters, arg = n->call.first_argument;
    while (p && arg && !c->error->message)
    {
        expr(c, arg, node(c, p)->binding.type.type, depth + 1, 0);
        p = node(c, p)->next;
        arg = node(c, arg)->next_argument;
    }
    if (p || arg)
        fail(c, arg ? node(c, arg)->span : n->span, "wrong argument count");
    return fn->function.type.type;
}
static struct value expr(struct checker *c, ast_id id, Type expected, unsigned depth, ast_id store)
{
    const struct ast_node *n = node(c, id);
    struct semantic_info info = metadata(c, id);
    struct value v = {0};
    if (depth > 256)
        fail(c, n->span, "semantic nesting limit exceeded");
    if (c->error->message)
        return v;
    Type context = info.convert_to ? info.convert_from : expected;
    size_t error_id = 0;
    switch (n->kind)
    {
    case AST_INTEGER:
        v = literal(c, n->span, context, false);
        break;
    case AST_FLOAT:
        v.type = floating(context) ? context : TOKEN_KW_FLOAT64;
        break;
    case AST_TRUE:
    case AST_FALSE:
        v.type = TOKEN_KW_BOOL;
        break;
    case AST_STRING:
        v.type = TOKEN_KW_STRING;
        break;
    case AST_CHARACTER:
        v.type = TOKEN_KW_CHAR;
        break;
    case AST_GROUP:
        /* A conversion needs a payload before its result can be stored. */
        v = expr(c, n->inner, context, depth + 1, info.convert_to ? 0 : store);
        break;
    case AST_IDENTIFIER:
    {
        ast_id d = c->slots[id].target;
        if (!d || node(c, d)->kind == AST_FUNCTION)
        {
            fail(c, n->span, "expected a value");
            break;
        }
        if (c->live && c->state[d] == EMPTY)
            fail(c, n->span, "read before initialization");
        if (c->live && (c->state[d] == CONSUMED || c->state[d] == MAYBE_PENDING))
            fail(c, n->span, "result already consumed on a path");
        error_id = c->slots[d].error_id;
        if (c->live && error_id)
            c->state[d] = CONSUMED;
        v.type = c->slots[d].type;
        break;
    }
    case AST_CALL:
        v.type = call(c, n, depth);
        if (callee(c, n))
            error_id = metadata(c, callee(c, n)).error_id;
        break;
    case AST_UNARY:
    {
        Type op = n->unary.op.type;
        const struct ast_node *operand = node(c, n->unary.operand);
        if (op == TOKEN_MINUS && operand->kind == AST_INTEGER &&
            !metadata(c, n->unary.operand).convert_to)
            v = literal(c, operand->span, context, true);
        else
        {
            v = expr(c, n->unary.operand, op == TOKEN_NOT ? TOKEN_KW_BOOL : context, depth + 1, 0);
            if (op != TOKEN_NOT && !numeric(v.type))
                fail(c, n->span, "expected numeric operand");
            if (op == TOKEN_MINUS && v.constant && v.magnitude)
                v.negative = !v.negative;
        }
        break;
    }
    case AST_BINARY:
    {
        Type op = n->binary.op.type;
        bool logical = op == TOKEN_AND || op == TOKEN_OR, cmp = comparison(op);
        Type t = logical ? TOKEN_KW_BOOL : cmp ? TOKEN_EOF : context;
        if (!t)
            t = hint(c, n->binary.left, depth);
        if (!t)
            t = hint(c, n->binary.right, depth);
        struct value a = expr(c, n->binary.left, t, depth + 1, 0);
        unsigned char *before = NULL;
        const struct ast_node *left = node(c, ungroup(c, n->binary.left));
        bool known = left->kind == AST_TRUE || left->kind == AST_FALSE;
        bool skip = logical && known && ((left->kind == AST_TRUE) == (op == TOKEN_OR));
        bool live = c->live;
        if (skip)
            c->live = false;
        if (logical && c->info && (!known || skip))
        {
            before = malloc(c->size);
            if (!before)
            {
                fail(c, n->span, "out of memory");
                break;
            }
            memcpy(before, c->state, c->size);
        }
        struct value b = expr(c, n->binary.right, a.type, depth + 1, 0);
        c->live = live;
        if (before)
        {
            for (size_t i = 1; i < c->size; i++)
                if (before[i] != c->state[i])
                    c->state[i] = skip ? before[i] : MAYBE_PENDING;
            free(before);
        }
        if (a.type == TOKEN_KW_VOID)
            fail(c, n->span, "void operand");
        if (!logical && op != TOKEN_EQUAL && op != TOKEN_NOT_EQUAL && !numeric(a.type))
            fail(c, n->span, "expected numeric operands");
        if (op == TOKEN_PERCENT && !integer(a.type))
            fail(c, n->span, "expected integer operands");
        v.type = logical || cmp ? TOKEN_KW_BOOL : a.type;
        if (!c->error->message && !logical && !cmp && integer(a.type))
            v = fold(c, n, a, b);
        break;
    }
    default:
        fail(c, n->span, "unsupported member or index");
        break;
    }
    if (c->error->message)
        return v;
    if (c->facts)
        c->facts[id].type = v.type;
    if (error_id)
    {
        if (info.action == RESULT_PROPAGATE)
        {
            if (metadata(c, c->function).error_id != error_id)
                fail(c, n->span, "incompatible propagation");
            else
                pending(c, n->span);
        }
        else if (info.action == RESULT_DISMISS || info.action == RESULT_INSPECT)
        {
            if (info.action == RESULT_INSPECT && (!info.handles_success || !info.handles_error))
                fail(c, n->span, "incomplete result inspection");
            v.type = TOKEN_KW_VOID;
        }
        else if (store && !info.convert_to)
        {
            c->slots[store].error_id = error_id;
            c->slots[store].origin = n->span;
            c->state[store] = PENDING;
        }
        else
            fail(c, n->span, "unhandled result");
    }
    else if (info.action)
        fail(c, n->span, "expected fallible result");
    if (v.constant && !fits(v))
        fail(c, n->span,
             n->kind == AST_INTEGER ? "integer literal out of range" : "integer overflow");
    if (info.convert_to)
    {
        if (info.convert_from && info.convert_from != v.type)
            fail(c, n->span, "conversion source mismatch");
        if (!integer(v.type) || !integer(info.convert_to))
            fail(c, n->span, "unsupported conversion");
        else
        {
            v.type = info.convert_to;
            if (v.constant && !fits(v))
                fail(c, n->span, "conversion out of range");
        }
    }
    if (expected && v.type != expected)
        fail(c, n->span, "type mismatch");
    return v;
}

struct path
{
    unsigned char *state;
    bool live;
};
struct loop
{
    struct path update, exit;
    ast_id body;
};
static struct path save(struct checker *c)
{
    struct path p = {malloc(c->size), c->live};
    if (p.state)
        memcpy(p.state, c->state, c->size);
    else
        fail(c, c->file->site, "out of memory");
    return p;
}
/* Only paths that reach a join participate in definite assignment.
   A possibly outstanding obligation survives until every path handles it. */
static void join(struct checker *c, struct path *dest)
{
    if (!c->live)
        return;
    if (!dest->live)
    {
        memcpy(dest->state, c->state, c->size);
        dest->live = true;
        return;
    }
    for (size_t i = 1; i < c->size; i++)
    {
        unsigned char a = dest->state[i], b = c->state[i];
        if (a == b)
            continue;
        if (a == PENDING || b == PENDING || a == MAYBE_PENDING || b == MAYBE_PENDING)
            dest->state[i] = MAYBE_PENDING;
        else
            dest->state[i] = EMPTY;
    }
}
static void restore(struct checker *c, struct path p)
{
    memcpy(c->state, p.state, c->size);
    c->live = p.live;
}
static struct source_span closing(const struct ast_node *block)
{
    struct source_span s = block->span;
    s.start = s.end;
    s.start.column--;
    s.start.offset--;
    return s;
}
static void statement(struct checker *c, ast_id id, struct loop *loop);
static void branch(struct checker *c, const struct ast_node *n, struct loop *loop)
{
    expr(c, n->control.condition, TOKEN_KW_BOOL, 0, 0);
    struct path start = save(c);
    if (!start.state)
        return;
    enum ast_kind condition = node(c, ungroup(c, n->control.condition))->kind;
    if (condition == AST_FALSE)
        c->live = false;
    statement(c, n->control.body, loop);
    struct path yes = save(c);
    if (yes.state)
    {
        restore(c, start);
        if (condition == AST_TRUE)
            c->live = false;
        statement(c, n->control.alternative, loop);
        join(c, &yes);
        restore(c, yes);
        free(yes.state);
    }
    free(start.state);
}
static void iteration(struct checker *c, const struct ast_node *n, struct loop *parent)
{
    statement(c, n->control.init, parent);
    struct path entry = save(c);
    if (!entry.state)
        return;
    if (n->control.condition)
        expr(c, n->control.condition, TOKEN_KW_BOOL, 0, 0);
    struct loop loop = {save(c), save(c), n->control.body};
    loop.update.live = false;
    if (loop.update.state && loop.exit.state)
    {
        if (n->control.condition && node(c, ungroup(c, n->control.condition))->kind == AST_FALSE)
            c->live = false;
        statement(c, n->control.body, &loop);
        join(c, &loop.update);
        restore(c, loop.update);
        statement(c, n->control.update, &loop);
        /* A second iteration can revisit every use in the condition and body.
           Ordinary assignments are monotone. Result consumption is not. */
        if (c->live && c->info)
            for (size_t i = 1; i < c->size; i++)
                if (c->slots[i].error_id && entry.state[i] != c->state[i] &&
                    (entry.state[i] == PENDING || c->state[i] == PENDING ||
                     c->state[i] == MAYBE_PENDING))
                    fail(c, n->span, "result obligation changes across loop");
        restore(c, loop.exit);
        ast_id init = n->control.init;
        if (init && node(c, init)->kind == AST_LOCAL)
        {
            if (c->live && !c->error->message &&
                (c->state[init] == PENDING || c->state[init] == MAYBE_PENDING))
            {
                fail(c, closing(node(c, loop.body)), "unhandled result");
                c->error->related = c->slots[init].origin;
            }
            c->state[init] = EMPTY;
        }
    }
    free(entry.state);
    free(loop.update.state);
    free(loop.exit.state);
}
static void statement(struct checker *c, ast_id id, struct loop *loop)
{
    if (!id || c->error->message)
        return;
    const struct ast_node *n = node(c, id);
    switch (n->kind)
    {
    case AST_BLOCK:
        for (ast_id s = n->first; s && !c->error->message; s = node(c, s)->next)
            statement(c, s, loop);
        for (ast_id s = n->first; s && !c->error->message; s = node(c, s)->next)
        {
            if (node(c, s)->kind != AST_LOCAL)
                continue;
            if (c->live && (c->state[s] == PENDING || c->state[s] == MAYBE_PENDING))
            {
                fail(c, closing(n), "unhandled result");
                c->error->related = c->slots[s].origin;
            }
            c->state[s] = EMPTY;
        }
        break;
    case AST_LOCAL:
    {
        Type t = n->binding.type.type;
        if (n->binding.initializer)
        {
            struct value v = expr(c, n->binding.initializer, t == TOKEN_KW_VAR ? TOKEN_EOF : t, 0,
                                  t == TOKEN_KW_VAR ? id : 0);
            if (t == TOKEN_KW_VAR)
                t = v.type;
            if (c->state[id] != PENDING)
            {
                if (t == TOKEN_KW_VOID)
                    fail(c, n->span, "void initializer");
                c->state[id] = READY;
            }
        }
        c->slots[id].type = t;
        break;
    }
    case AST_SIMPLE:
        if (!n->simple.right)
            expr(c, n->simple.left, TOKEN_EOF, 0, 0);
        else
        {
            ast_id d = c->slots[ungroup(c, n->simple.left)].target;
            if (!d || node(c, d)->kind != AST_LOCAL || c->slots[d].error_id)
                fail(c, node(c, n->simple.left)->span, "expected writable local");
            else
            {
                expr(c, n->simple.right, c->slots[d].type, 0, 0);
                c->state[d] = READY;
            }
        }
        break;
    case AST_IF:
        branch(c, n, loop);
        break;
    case AST_WHILE:
    case AST_FOR:
        iteration(c, n, loop);
        break;
    case AST_RETURN:
    {
        Type t = c->slots[c->function].type;
        if (n->inner && t == TOKEN_KW_VOID)
            fail(c, node(c, n->inner)->span, "unexpected return value");
        else if (n->inner)
            expr(c, n->inner, t, 0, 0);
        else if (t != TOKEN_KW_VOID)
            fail(c, n->span, "missing return value");
        if (!c->error->message)
            pending(c, n->span);
        c->live = false;
        break;
    }
    case AST_BREAK:
    case AST_CONTINUE:
        if (!loop)
            fail(c, n->span, "loop exit outside loop");
        else
        {
            if (c->live && c->info)
                for (size_t i = 1; i < c->size; i++)
                {
                    if ((c->state[i] == PENDING || c->state[i] == MAYBE_PENDING) &&
                        node(c, i)->span.start.offset >= node(c, loop->body)->span.start.offset)
                    {
                        fail(c, n->span, "unhandled result");
                        c->error->related = c->slots[i].origin;
                        break;
                    }
                }
            join(c, n->kind == AST_BREAK ? &loop->exit : &loop->update);
        }
        c->live = false;
        break;
    default:
        fail(c, n->span, "invalid statement");
        break;
    }
}
bool check_semantics(const struct resolve_module *file, const struct semantic_info *info,
                     enum shadow_mode shadow, resolve_listener listener, void *context,
                     struct semantic_error *error)
{
    return analyze_semantics(file, info, shadow, listener, context, error, NULL);
}
bool analyze_semantics(const struct resolve_module *file, const struct semantic_info *info,
                       enum shadow_mode shadow, resolve_listener listener, void *context,
                       struct semantic_error *error, struct semantic_fact *facts)
{
    if (!error)
        return false;
    *error = (struct semantic_error){0};
    if (!file || !file->tree || file->import_count || file->tree->count == SIZE_MAX)
    {
        error->message = "invalid semantic input";
        return false;
    }
    struct checker c = {.file = file,
                        .facts = facts,
                        .info = info,
                        .listener = listener,
                        .context = context,
                        .error = error,
                        .size = file->tree->count + 1};
    c.slots = calloc(c.size, sizeof *c.slots);
    c.state = calloc(c.size, 1);
    c.sites = calloc(c.size, sizeof *c.sites);
    bool ok = false;
    if (!c.slots || !c.state || !c.sites)
    {
        fail(&c, file->site, "out of memory");
        goto done;
    }
    for (ast_id i = 1; i < c.size; i++)
    {
        const struct ast_node *n = node(&c, i);
        struct source_span span;
        switch (n->kind)
        {
        case AST_IDENTIFIER:
            span = n->span;
            break;
        case AST_FUNCTION:
            span = n->function.name;
            c.slots[i].type = n->function.type.type;
            break;
        case AST_PARAMETER:
        case AST_LOCAL:
            span = n->binding.name;
            c.slots[i].type = n->binding.type.type;
            break;
        default:
            continue;
        }
        c.sites[c.count++] = (struct site){span.start.offset, i};
    }
    qsort(c.sites, c.count, sizeof *c.sites, compare_site);
    enum resolve_status status = resolve_names(file, 1, shadow, bind, &c);
    if (status != RESOLVE_OK)
    {
        if (status != RESOLVE_FAILED)
            fail(&c, file->site, "resolver failure");
        goto done;
    }
    for (ast_id f = node(&c, file->root)->first; f && !error->message; f = node(&c, f)->next)
    {
        const struct ast_node *fn = node(&c, f);
        c.function = f;
        c.live = true;
        for (ast_id p = fn->function.parameters; p; p = node(&c, p)->next)
            c.state[p] = READY;
        statement(&c, fn->function.body, NULL);
        if (!error->message && c.live && fn->function.type.type != TOKEN_KW_VOID)
            fail(&c, closing(node(&c, fn->function.body)), "missing return");
    }
    ok = !error->message;
    if (ok && facts)
        for (ast_id i = 1; i < c.size; ++i)
        {
            if (c.slots[i].type)
                facts[i].type = c.slots[i].type;
            facts[i].target = c.slots[i].target;
            facts[i].error_id = c.slots[i].error_id;
        }
done:
    free(c.sites);
    free(c.state);
    free(c.slots);
    return ok;
}
