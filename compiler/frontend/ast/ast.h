#ifndef ARKEN_AST_H
#define ARKEN_AST_H

#include "../lexer/lexer.h"

enum ast_kind
{
    AST_IDENTIFIER,
    AST_INTEGER,
    AST_FLOAT,
    AST_STRING,
    AST_CHARACTER,
    AST_TRUE,
    AST_FALSE
};

struct ast_node
{
    enum ast_kind kind;
    struct source_span span;
};

/* One-based, owner-local IDs survive growth. Zero never names a node. */
typedef size_t ast_id;
#define AST_INVALID_ID ((ast_id)0)

/* Unique owner. Do not copy or modify its fields. The caller retains immutable
 * source bytes and the ID mapping for as long as their spans are in use. */
struct ast
{
    struct ast_node *nodes;
    size_t count;
    size_t capacity;
};

enum ast_status
{
    AST_SUCCESS,
    AST_INVALID_ARGUMENT,
    AST_UNSUPPORTED_TOKEN,
    AST_ALLOCATION_ERROR
};

/* Initialize fresh storage. Dispose before reinitializing a live owner. */
void ast_init(struct ast *tree);
void ast_dispose(struct ast *tree);

/* Accepts a strict lexer token. Failure leaves the tree unchanged and
 * clears the output ID when supplied. */
enum ast_status ast_add_leaf(struct ast *tree, const struct token *token, ast_id *out);

/* NULL for invalid IDs. Reacquire pointers after any operation that may grow storage. */
const struct ast_node *ast_get(const struct ast *tree, ast_id id);

#endif
