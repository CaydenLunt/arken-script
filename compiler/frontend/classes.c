#include "classes.h"
#include <stdlib.h>
#include <string.h>

static bool reject(struct semantic_error *e, const char *why, struct source_span site,
                   struct source_span related)
{
    *e = (struct semantic_error){why, site, related};
    return false;
}
static const struct concrete_class *lookup(struct class_table t, struct class_key key)
{
    if (key.name)
        for (size_t i = 0; i < t.count; i++)
        {
            const struct concrete_class *c = &t.classes[i];
            if (c->key.specialization == key.specialization && !strcmp(c->key.name, key.name))
                return c;
        }
    return NULL;
}
static const struct class_member *member(const struct concrete_class *c, const char *name)
{
    if (name)
        for (size_t i = 0; i < c->count; i++)
            if (!strcmp(c->members[i].name, name))
                return &c->members[i];
    return NULL;
}
bool validate_classes(struct class_table t, struct semantic_error *e)
{
    *e = (struct semantic_error){0};
    if (t.count && !t.classes)
    {
        e->message = "missing class table";
        return false;
    }
    for (size_t i = 0; i < t.count; i++)
    {
        const struct concrete_class *c = &t.classes[i];
        if (!c->key.name || !*c->key.name || (c->count && !c->members))
            return reject(e, "invalid class", c->site, c->site);
        const struct concrete_class *first = lookup(t, c->key);
        if (first != c)
            return reject(e, "ambiguous specialization", c->site, first->site);
        for (size_t j = 0; j < c->count; j++)
        {
            const struct class_member *m = &c->members[j];
            if (!m->name || !*m->name || (m->method && m->contained.name))
                return reject(e, "invalid member", m->site, c->site);
            const struct class_member *other = member(c, m->name);
            if (other != m)
                return reject(e, "ambiguous member", m->site, other->site);
        }
    }
    /* Iterative depth-first walk follows instance storage only. Method
       recursion and static references do not contribute to object size. */
    struct visit
    {
        size_t next, parent;
        bool active, done;
    };
    struct visit *v = calloc(t.count, sizeof *v);
    if (t.count && !v)
    {
        e->message = "out of memory";
        return false;
    }
    for (size_t root = 0; root < t.count; root++)
    {
        if (v[root].done)
            continue;
        v[root].parent = t.count;
        size_t i = root;
        while (i < t.count)
        {
            const struct concrete_class *c = &t.classes[i];
            v[i].active = true;
            if (v[i].next == c->count)
            {
                v[i].active = false;
                v[i].done = true;
                i = v[i].parent;
                continue;
            }
            const struct class_member *m = &c->members[v[i].next++];
            if (!m->contained.name)
                continue;
            const struct concrete_class *dest = lookup(t, m->contained);
            if (!dest)
            {
                free(v);
                return reject(e, "unknown specialization", m->site, c->site);
            }
            size_t child = (size_t)(dest - t.classes);
            if (m->is_static || v[child].done)
                continue;
            if (v[child].active)
            {
                free(v);
                return reject(e, "recursive value field", m->site, dest->site);
            }
            v[child].parent = i;
            i = child;
        }
    }
    free(v);
    return true;
}
const struct class_member *resolve_member(struct class_table t, struct class_key receiver,
                                          const struct concrete_class *caller, bool static_receiver,
                                          const struct member_use *path, size_t length, bool call,
                                          struct semantic_error *e)
{
    *e = (struct semantic_error){0};
    if (!length || !path)
    {
        e->message = "empty member path";
        return NULL;
    }
    const struct concrete_class *c = lookup(t, receiver);
    for (size_t i = 0; i < length; i++)
    {
        struct member_use use = path[i];
        if (!c)
        {
            reject(e, "unknown specialization", use.site, use.site);
            return NULL;
        }
        const struct class_member *m = member(c, use.name);
        if (!m)
        {
            reject(e, "unknown member", use.site, c->site);
            return NULL;
        }
        const char *why = NULL;
        if (!m->public_access && caller != c)
            why = "private member";
        else if (static_receiver != m->is_static)
            why = "wrong receiver";
        else if (m->method != (call && i + 1 == length))
            why = "expected direct member access";
        else if (i + 1 == length)
            return m;
        else if (!m->contained.name)
            why = "expected composed field";
        if (why)
        {
            reject(e, why, use.site, m->site);
            return NULL;
        }
        static_receiver = false;
        c = lookup(t, m->contained);
    }
    return NULL;
}
bool check_construction(const struct concrete_class *c, const struct member_use *writes,
                        size_t count, struct source_span exposure, struct semantic_error *e)
{
    *e = (struct semantic_error){0};
    if (!c || (count && !writes))
        return reject(e, "invalid construction", exposure, exposure);
    for (size_t i = 0; i < count; i++)
    {
        const struct class_member *m = member(c, writes[i].name);
        if (!m || m->method || m->is_static)
            return reject(e, "expected instance field", writes[i].site, m ? m->site : c->site);
        for (size_t j = 0; j < i; j++)
            if (!strcmp(writes[i].name, writes[j].name))
                return reject(e, "duplicate field initialization", writes[i].site, writes[j].site);
    }
    for (size_t i = 0; i < c->count; i++)
    {
        const struct class_member *m = &c->members[i];
        if (m->method || m->is_static)
            continue;
        size_t j = 0;
        while (j < count && strcmp(writes[j].name, m->name))
            j++;
        if (j == count)
            return reject(e, "uninitialized field", exposure, m->site);
    }
    return true;
}
