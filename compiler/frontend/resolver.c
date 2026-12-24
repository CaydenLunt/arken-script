#include "resolver.h"
#include <stdlib.h>
#include <string.h>

struct spelling
{
    const char *data;
    size_t size;
};
struct binding
{
    struct spelling name;
    struct source_span site, target;
    const struct resolve_module *qualifier;
};
struct resolver
{
    const struct resolve_module *modules, *file;
    size_t count;
    struct binding *bindings;
    size_t used, base, capacity;
    struct source_span function;
    enum shadow_mode shadow;
    resolve_listener listener;
    void *context;
    enum resolve_status status;
};

static void emit(struct resolver *r, enum resolve_event event, struct source_span use,
                 struct source_span related)
{
    if (r->status == RESOLVE_NO_MEMORY)
        return;
    if (event != RESOLVED_NAME && !(event == RESOLVE_SHADOW && r->shadow == SHADOW_WARN))
        r->status = RESOLVE_FAILED;
    if (r->listener)
        r->listener(r->context, event, use, related);
}

static struct spelling spelling(const struct resolve_module *file, struct source_span span)
{
    return (struct spelling){file->bytes + span.start.offset, span.end.offset - span.start.offset};
}

static bool same(struct spelling a, struct spelling b)
{
    return a.size == b.size && !memcmp(a.data, b.data, a.size);
}

static const struct resolve_module *find_module(const struct resolver *r, const char *name)
{
    for (size_t i = 0; i < r->count; i++)
        if (!strcmp(name, r->modules[i].name))
            return &r->modules[i];
    return NULL;
}

static bool module_name(const char *name)
{
    struct lexer lexer = {name, strlen(name), 0, {0, 1, 1}};
    struct token t;
    struct lexer_diagnostic diagnostic;
    size_t offset = 0;
    for (;;)
    {
        if (lexer_next_token(&lexer, &t, &diagnostic) != 0 || t.type != TOKEN_IDENTIFIER ||
            t.span.start.offset != offset)
            return false;
        offset = t.span.end.offset;
        if (!name[offset])
            return true;
        if (name[offset] != '.')
            return false;
        if (lexer_next_token(&lexer, &t, &diagnostic) != 0 || t.type != TOKEN_DOT)
            return false;
        offset = t.span.end.offset;
    }
}

/* Iterative DFS avoids using the C stack for input-sized import chains. */
struct visit
{
    size_t next;
    bool active, done;
    const struct resolve_module *parent;
};
static enum resolve_status check_graph(struct resolver *r)
{
    struct visit *visits = calloc(r->count, sizeof *visits);
    if (!visits)
        return RESOLVE_NO_MEMORY;
    for (size_t i = 0; i < r->count; i++)
    {
        const struct resolve_module *m = &r->modules[i];
        if (visits[i].done)
            continue;
        while (m)
        {
            struct visit *v = &visits[m - r->modules];
            v->active = true;
            if (v->next == m->import_count)
            {
                v->done = true;
                v->active = false;
                m = v->parent;
                continue;
            }
            const struct resolve_import *edge = &m->imports[v->next++];
            const struct resolve_module *target = find_module(r, edge->module);
            if (!target)
            {
                emit(r, RESOLVE_UNKNOWN, edge->site, m->site);
                continue;
            }
            struct visit *to = &visits[target - r->modules];
            if (to->active)
            {
                emit(r, RESOLVE_CYCLE, edge->site,
                     target == m ? m->site : target->imports[to->next - 1].site);
            }
            else if (!to->done)
            {
                to->parent = m;
                m = target;
            }
        }
    }
    free(visits);
    return r->status;
}

static const struct ast_node *exported(struct resolver *r, const struct resolve_module *m,
                                       struct spelling name, struct source_span use)
{
    const struct ast *tree = m->tree;
    for (ast_id id = ast_get(tree, m->root)->first; id; id = ast_get(tree, id)->next)
    {
        const struct ast_node *fn = ast_get(tree, id);
        if (!same(spelling(m, fn->function.name), name))
            continue;
        for (size_t i = 0; i < m->export_count; i++)
            if (m->exports[i] == id)
                return fn;
        emit(r, RESOLVE_PRIVATE, use, fn->function.name);
        return NULL;
    }
    emit(r, RESOLVE_UNKNOWN, use, m->site);
    return NULL;
}

static const struct binding *lookup(const struct resolver *r, struct spelling name)
{
    for (size_t i = r->used; i > 0; i--)
        if (same(r->bindings[i - 1].name, name))
            return &r->bindings[i - 1];
    return NULL;
}

static bool grow_bindings(struct resolver *r)
{
    if (r->capacity > SIZE_MAX / sizeof *r->bindings / 2)
        return false;
    size_t capacity = r->capacity ? r->capacity * 2 : 16;
    struct binding *next = realloc(r->bindings, capacity * sizeof *next);
    if (!next)
        return false;
    r->bindings = next;
    r->capacity = capacity;
    return true;
}

static void bind_name(struct resolver *r, struct binding b)
{
    if (r->status == RESOLVE_NO_MEMORY)
        return;
    const struct binding *old = lookup(r, b.name);
    if (old)
    {
        if (old >= r->bindings + r->base)
        {
            emit(r, RESOLVE_DUPLICATE, b.site, old->site);
            return;
        }
        if (r->shadow != SHADOW_OFF)
            emit(r, RESOLVE_SHADOW, b.site, old->site);
    }
    /* Only scope offsets survive growth. The old lookup pointer expires here. */
    if (r->used == r->capacity && !grow_bindings(r))
    {
        r->status = RESOLVE_NO_MEMORY;
        return;
    }
    r->bindings[r->used++] = b;
}

static void declare_name(struct resolver *r, struct source_span site)
{
    bind_name(r, (struct binding){spelling(r->file, site), site, site, NULL});
}

static void bind_import(struct resolver *r, const struct resolve_import *edge)
{
    const struct resolve_module *m = find_module(r, edge->module);
    const char *tail = strrchr(m->name, '.');
    const char *name = edge->symbol ? edge->symbol : (tail ? tail + 1 : m->name);
    struct binding b = {{name, strlen(name)}, edge->site, m->site, m};
    if (edge->symbol)
    {
        const struct ast_node *fn = exported(r, m, b.name, edge->site);
        if (!fn)
            return;
        b.target = fn->function.name;
        b.qualifier = NULL;
    }
    bind_name(r, b);
}

/* Parser expressions occupy a contiguous postorder interval. Find its first
 * leaf iteratively so long binary and postfix chains cannot overflow the stack. */
static ast_id first_leaf(const struct ast *tree, ast_id id)
{
    for (;;)
    {
        const struct ast_node *n = ast_get(tree, id);
        switch (n->kind)
        {
        case AST_GROUP:
            id = n->inner;
            break;
        case AST_BINARY:
            id = n->binary.left;
            break;
        case AST_UNARY:
            id = n->unary.operand;
            break;
        case AST_CALL:
            id = n->call.callee;
            break;
        case AST_INDEX:
            id = n->index.base;
            break;
        case AST_MEMBER:
            id = n->member.base;
            break;
        default:
            return id;
        }
    }
}

static void references(struct resolver *r, ast_id root)
{
    if (!root || r->status == RESOLVE_NO_MEMORY)
        return;
    const struct ast *tree = r->file->tree;
    for (ast_id id = first_leaf(tree, root); id <= root; id++)
    {
        const struct ast_node *n = ast_get(tree, id);
        if (n->kind != AST_IDENTIFIER)
            continue;
        const struct binding *b = lookup(r, spelling(r->file, n->span));
        if (!b)
        {
            emit(r, RESOLVE_UNKNOWN, n->span, r->function);
            continue;
        }
        emit(r, RESOLVED_NAME, n->span, b->target);
        if (!b->qualifier)
            continue;
        const struct ast_node *next = id < root ? ast_get(tree, id + 1) : NULL;
        if (!next || next->kind != AST_MEMBER || next->member.base != id)
        {
            emit(r, RESOLVE_NEEDS_MEMBER, n->span, b->site);
            continue;
        }
        struct source_span member = next->member.name;
        const struct ast_node *fn = exported(r, b->qualifier, spelling(r->file, member), member);
        if (fn)
            emit(r, RESOLVED_NAME, member, fn->function.name);
    }
}

static void statement(struct resolver *r, ast_id id);
static void statements(struct resolver *r, ast_id block)
{
    const struct ast *tree = r->file->tree;
    for (ast_id id = ast_get(tree, block)->first; id; id = ast_get(tree, id)->next)
        statement(r, id);
}

static void statement(struct resolver *r, ast_id id)
{
    if (!id || r->status == RESOLVE_NO_MEMORY)
        return;
    const struct ast_node *n = ast_get(r->file->tree, id);
    size_t outer = r->base;
    switch (n->kind)
    {
    case AST_LOCAL:
        references(r, n->binding.initializer);
        declare_name(r, n->binding.name);
        break;
    case AST_SIMPLE:
        references(r, n->simple.left);
        references(r, n->simple.right);
        break;
    case AST_RETURN:
        references(r, n->inner);
        break;
    case AST_BLOCK:
        r->base = r->used;
        statements(r, id);
        r->used = r->base;
        r->base = outer;
        break;
    case AST_FOR:
    case AST_IF:
    case AST_WHILE:
        r->base = r->used;
        statement(r, n->control.init);
        references(r, n->control.condition);
        statement(r, n->control.update);
        statement(r, n->control.body);
        statement(r, n->control.alternative);
        r->used = r->base;
        r->base = outer;
        break;
    default:
        break;
    }
}

static enum resolve_status resolve_file(struct resolver *r, const struct resolve_module *m)
{
    const struct ast *tree = m->tree;
    r->bindings = NULL;
    r->capacity = 0;
    r->file = m;
    r->base = r->used = 0;
    ast_id first = ast_get(tree, m->root)->first;
    for (ast_id id = first; id; id = ast_get(tree, id)->next)
        declare_name(r, ast_get(tree, id)->function.name);
    for (size_t i = 0; i < m->import_count; i++)
        bind_import(r, &m->imports[i]);
    r->base = r->used;
    for (ast_id id = first; id; id = ast_get(tree, id)->next)
    {
        const struct ast_node *fn = ast_get(tree, id);
        r->function = fn->function.name;
        for (ast_id arg = fn->function.parameters; arg; arg = ast_get(tree, arg)->next)
            declare_name(r, ast_get(tree, arg)->binding.name);
        statements(r, fn->function.body);
        r->used = r->base;
    }
    free(r->bindings);
    return r->status;
}

enum resolve_status resolve_names(const struct resolve_module *modules, size_t count,
                                  enum shadow_mode shadow, resolve_listener listener, void *context)
{
    if (!modules || !count || shadow > SHADOW_ERROR)
        return RESOLVE_INVALID_INPUT;
    struct resolver r = {.modules = modules,
                         .count = count,
                         .shadow = shadow,
                         .listener = listener,
                         .context = context};
    for (size_t i = 0; i < count; i++)
    {
        const struct resolve_module *m = &modules[i];
        const struct ast_node *root = ast_get(m->tree, m->root);
        if (!root || root->kind != AST_SOURCE || !m->bytes || !m->name ||
            (m->import_count && !m->imports) || (m->export_count && !m->exports))
            return RESOLVE_INVALID_INPUT;
        for (size_t j = 0; j < m->import_count; j++)
            if (!m->imports[j].module)
                return RESOLVE_INVALID_INPUT;
        for (size_t j = 0; j < m->export_count; j++)
        {
            const struct ast_node *fn = ast_get(m->tree, m->exports[j]);
            if (!fn || fn->kind != AST_FUNCTION || fn->span.source_id != root->span.source_id)
                return RESOLVE_INVALID_INPUT;
        }
        if (!module_name(m->name))
            emit(&r, RESOLVE_BAD_MODULE, m->site, m->site);
        for (size_t j = 0; j < i; j++)
            if (!strcmp(m->name, modules[j].name))
                emit(&r, RESOLVE_DUPLICATE, m->site, modules[j].site);
    }
    if (r.status != RESOLVE_OK)
        return r.status;
    enum resolve_status graph = check_graph(&r);
    if (graph != RESOLVE_OK)
        return graph;
    for (size_t i = 0; i < count; i++)
        if (resolve_file(&r, &modules[i]) == RESOLVE_NO_MEMORY)
            return RESOLVE_NO_MEMORY;
    return r.status;
}
