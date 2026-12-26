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
    size_t previous;
};
struct member
{
    ast_id id;
    size_t next, head;
    bool visible;
};
struct module_index
{
    size_t head, next;
    struct member *members;
    size_t count;
};
struct resolver
{
    const struct resolve_module *modules, *file;
    size_t count;
    struct binding *bindings;
    size_t used, base, capacity;
    size_t *heads;
    struct module_index *index;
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

/* All chains use one-based offsets. Exact comparisons resolve collisions. */
static size_t bucket(struct spelling name, size_t count)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < name.size; ++i)
        hash = (hash ^ (unsigned char)name.data[i]) * 16777619u;
    return hash % count;
}

static size_t module_bucket(const struct resolver *r, const char *name)
{
    return bucket((struct spelling){name, strlen(name)}, r->count);
}

static const struct resolve_module *find_module(const struct resolver *r, const char *name)
{
    size_t id = r->index[module_bucket(r, name)].head;
    for (; id; id = r->index[id - 1].next)
        if (!strcmp(name, r->modules[id - 1].name))
            return &r->modules[id - 1];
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

static struct member *find_member(const struct module_index *idx, const struct resolve_module *m,
                                  struct spelling name)
{
    size_t id = idx->members[bucket(name, idx->count)].head;
    for (; id; id = idx->members[id - 1].next)
    {
        struct member *entry = &idx->members[id - 1];
        const struct ast_node *fn = ast_get(m->tree, entry->id);
        if (same(spelling(m, fn->function.name), name))
            return entry;
    }
    return NULL;
}

static bool index_members(struct module_index *idx, const struct resolve_module *m)
{
    const struct ast *tree = m->tree;
    ast_id first = ast_get(tree, m->root)->first;
    size_t count = 0;
    for (ast_id id = first; id; id = ast_get(tree, id)->next)
        ++count;
    if (!count)
        return true;
    idx->members = calloc(count, sizeof *idx->members);
    if (!idx->members)
        return false;
    idx->count = count;
    /* Insert in reverse declaration order so the first declaration wins
     * even in a module that will later receive duplicate diagnostics. */
    size_t i = count;
    for (ast_id id = first; id; id = ast_get(tree, id)->next)
        idx->members[--i].id = id;
    for (i = 1; i <= count; ++i)
    {
        struct member *entry = &idx->members[i - 1];
        struct spelling name = spelling(m, ast_get(tree, entry->id)->function.name);
        size_t *head = &idx->members[bucket(name, count)].head;
        entry->next = *head;
        *head = i;
    }
    for (i = 0; i < m->export_count; ++i)
    {
        const struct ast_node *fn = ast_get(tree, m->exports[i]);
        struct member *entry = find_member(idx, m, spelling(m, fn->function.name));
        if (entry && entry->id == m->exports[i])
            entry->visible = true;
    }
    return true;
}

static const struct ast_node *exported(struct resolver *r, const struct resolve_module *m,
                                       struct spelling name, struct source_span use)
{
    struct module_index *idx = &r->index[m - r->modules];
    if (!idx->members && !index_members(idx, m))
    {
        r->status = RESOLVE_NO_MEMORY;
        return NULL;
    }
    struct member *entry = idx->count ? find_member(idx, m, name) : NULL;
    if (entry)
    {
        const struct ast_node *fn = ast_get(m->tree, entry->id);
        if (entry->visible)
            return fn;
        emit(r, RESOLVE_PRIVATE, use, fn->function.name);
        return NULL;
    }
    emit(r, RESOLVE_UNKNOWN, use, m->site);
    return NULL;
}

static const struct binding *lookup(const struct resolver *r, struct spelling name)
{
    if (!r->used)
        return NULL;
    for (size_t i = r->heads[bucket(name, r->capacity)]; i; i = r->bindings[i - 1].previous)
        if (same(r->bindings[i - 1].name, name))
            return &r->bindings[i - 1];
    return NULL;
}

static void push_binding(struct resolver *r)
{
    struct binding *b = &r->bindings[r->used];
    size_t *head = &r->heads[bucket(b->name, r->capacity)];
    b->previous = *head;
    *head = ++r->used;
}

static void leave_scope(struct resolver *r)
{
    while (r->used > r->base)
    {
        const struct binding *b = &r->bindings[--r->used];
        r->heads[bucket(b->name, r->capacity)] = b->previous;
    }
}

static bool grow_bindings(struct resolver *r)
{
    if (r->capacity > SIZE_MAX / sizeof *r->bindings / 2)
        return false;
    size_t capacity = r->capacity ? r->capacity * 2 : 16;
    size_t *heads = calloc(capacity, sizeof *heads);
    if (!heads)
        return false;
    struct binding *next = realloc(r->bindings, capacity * sizeof *next);
    if (!next)
    {
        free(heads);
        return false;
    }
    free(r->heads);
    r->heads = heads;
    r->bindings = next;
    r->capacity = capacity;
    size_t used = r->used;
    r->used = 0;
    while (r->used < used)
        push_binding(r);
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
    r->bindings[r->used] = b;
    push_binding(r);
}

static void declare_name(struct resolver *r, struct source_span site)
{
    bind_name(r, (struct binding){spelling(r->file, site), site, site, NULL, 0});
}

static void bind_import(struct resolver *r, const struct resolve_import *edge)
{
    const struct resolve_module *m = find_module(r, edge->module);
    const char *tail = strrchr(m->name, '.');
    const char *name = edge->symbol ? edge->symbol : (tail ? tail + 1 : m->name);
    struct binding b = {{name, strlen(name)}, edge->site, m->site, m, 0};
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
            /* The private output binding is available below ordinary declarations. */
            if (!same(spelling(r->file, n->span),
                      (struct spelling){"write_stdout", sizeof "write_stdout" - 1}))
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
        leave_scope(r);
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
        leave_scope(r);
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
    r->heads = NULL;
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
        leave_scope(r);
    }
    free(r->bindings);
    free(r->heads);
    return r->status;
}

static enum resolve_status resolve_all(struct resolver r)
{
    const struct resolve_module *modules = r.modules;
    size_t count = r.count;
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
        /* Append to preserve input order for all earlier duplicate sites. */
        size_t *link = &r.index[module_bucket(&r, m->name)].head;
        while (*link)
        {
            size_t j = *link - 1;
            if (!strcmp(m->name, modules[j].name))
                emit(&r, RESOLVE_DUPLICATE, m->site, modules[j].site);
            link = &r.index[j].next;
        }
        *link = i + 1;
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

enum resolve_status resolve_names(const struct resolve_module *modules, size_t count,
                                  enum shadow_mode shadow, resolve_listener listener, void *context)
{
    if (!modules || !count || shadow > SHADOW_ERROR)
        return RESOLVE_INVALID_INPUT;
    struct module_index single = {0};
    struct module_index *index = count == 1 ? &single : calloc(count, sizeof *index);
    if (!index)
        return RESOLVE_NO_MEMORY;
    enum resolve_status status = resolve_all((struct resolver){.modules = modules,
                                                               .count = count,
                                                               .index = index,
                                                               .shadow = shadow,
                                                               .listener = listener,
                                                               .context = context});
    for (size_t i = 0; i < count; ++i)
        free(index[i].members);
    if (count != 1)
        free(index);
    return status;
}
