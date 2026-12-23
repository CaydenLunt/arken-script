#ifndef ARKEN_RESOLVER_H
#define ARKEN_RESOLVER_H
#include "ast/ast.h"

struct resolve_import
{
    const char *module;
    const char *symbol; /* NULL binds the last component of module. */
    struct source_span site;
};

struct resolve_module
{
    const char *name;
    struct source_span site;
    const char *bytes;
    const struct ast *tree;
    ast_id root;
    const struct resolve_import *imports;
    size_t import_count;
    const ast_id *exports; /* Function IDs in this tree. */
    size_t export_count;
};

enum shadow_mode
{
    SHADOW_OFF,
    SHADOW_WARN,
    SHADOW_ERROR
};
enum resolve_event
{
    RESOLVED_NAME,
    RESOLVE_SHADOW,
    RESOLVE_DUPLICATE,
    RESOLVE_UNKNOWN,
    RESOLVE_PRIVATE,
    RESOLVE_CYCLE,
    RESOLVE_BAD_MODULE,
    RESOLVE_NEEDS_MEMBER
};
enum resolve_status
{
    RESOLVE_OK,
    RESOLVE_FAILED,
    RESOLVE_NO_MEMORY,
    RESOLVE_INVALID_INPUT
};

typedef void (*resolve_listener)(void *context, enum resolve_event event, struct source_span use,
                                 struct source_span related);

/* Borrow successful parser trees, their exact immutable source snapshots and metadata
 * for the duration of this call. Supply distinct source IDs and valid metadata spans.
 * Bindings are provisional until success. A NULL listener discards events. */
enum resolve_status resolve_names(const struct resolve_module *modules, size_t count,
                                  enum shadow_mode shadow, resolve_listener listener,
                                  void *context);
#endif
