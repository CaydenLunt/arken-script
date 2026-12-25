#ifndef ARKEN_SEMANTIC_H
#define ARKEN_SEMANTIC_H
#include "resolver.h"

struct semantic_error
{
    const char *message;
    struct source_span site, related;
};

/* Maximum representable magnitude for this sign. An unsigned type permits
   only zero when a literal is immediately negated. */
uint64_t semantic_integer_limit(enum token_type type, bool negative);

/* Optional array indexed by AST ID (tree->count + 1 entries).
   An error ID on a function describes its result. Zero means infallible.
   Operations on calls or stored result uses describe explicit host actions. */
enum result_action
{
    RESULT_NONE,
    RESULT_PROPAGATE,
    RESULT_DISMISS,
    RESULT_INSPECT
};
struct semantic_info
{
    size_t error_id;
    enum result_action action;
    bool handles_success, handles_error;
    /* Explicit checked integer conversion applied after evaluating this node. */
    enum token_type convert_from, convert_to;
};

/* Optional lowering output, indexed by AST ID. Valid only on success.
   type precedes explicit conversion. target is a resolved declaration ID. */
struct semantic_fact
{
    enum token_type type;
    ast_id target;
    size_t error_id;
};
bool analyze_semantics(const struct resolve_module *file, const struct semantic_info *metadata,
                       enum shadow_mode shadow, resolve_listener listener, void *context,
                       struct semantic_error *error, struct semantic_fact *facts);

/* One immutable parser source without imports. Resolves names before checking.
   Name failures go to the listener. Other failures set error->message. */
bool check_semantics(const struct resolve_module *file, const struct semantic_info *metadata,
                     enum shadow_mode shadow, resolve_listener listener, void *context,
                     struct semantic_error *error);
#endif
