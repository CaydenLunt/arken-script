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
    AST_FALSE,
    AST_GROUP,
    AST_CALL,
    AST_MEMBER,
    AST_INDEX,
    AST_UNARY,
    AST_BINARY,
    AST_SOURCE,
    AST_FUNCTION,
    AST_PARAMETER,
    AST_BLOCK,
    AST_LOCAL,
    AST_SIMPLE,
    AST_RETURN,
    AST_BREAK,
    AST_CONTINUE,
    AST_IF,
    AST_WHILE,
    AST_FOR
};

/* One-based, owner-local IDs survive growth. Zero never names a node. */
typedef size_t ast_id;
#define AST_INVALID_ID ((ast_id)0)

struct ast_node
{
    enum ast_kind kind;
    struct source_span span;
    ast_id next;          /* Function, parameter or statement sibling. */
    ast_id next_argument; /* Sibling link on argument roots only. */
    union
    {
        ast_id inner; /* Group or optional return value. */
        ast_id first; /* Source functions or block statements. */
        struct
        {
            struct token type;
            struct source_span name;
            ast_id parameters, body;
        } function;
        struct
        {
            struct token type;
            struct source_span name;
            ast_id initializer;
        } binding;
        struct
        {
            ast_id left, right;
        } simple;
        struct
        {
            ast_id init, condition, update, body, alternative;
        } control;
        struct
        {
            ast_id callee, first_argument;
        } call;
        struct
        {
            ast_id base;
            struct source_span name;
        } member;
        struct
        {
            ast_id base, subscript;
        } index;
        struct
        {
            struct token op;
            ast_id operand;
        } unary;
        struct
        {
            struct token op;
            ast_id left, right;
        } binary;
    };
};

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

/* Parser helper for completed nodes with children in this owner. */
enum ast_status ast_append(struct ast *tree, struct ast_node node, ast_id *out);

/* Accepts a strict lexer token. Failure leaves the tree unchanged and
 * clears the output ID when supplied. */
enum ast_status ast_add_leaf(struct ast *tree, const struct token *token, ast_id *out);

/* Link fresh, unpublished argument roots in construction order. Both must
 * belong to this owner and have no successor. Failure changes neither node. */
enum ast_status ast_link_argument(struct ast *tree, ast_id last, ast_id next);

/* NULL for invalid IDs. Reacquire pointers after any operation that may grow storage. */
const struct ast_node *ast_get(const struct ast *tree, ast_id id);

#endif
