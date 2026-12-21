#include "ast.h"
#include <stdlib.h>

void ast_init(struct ast *tree)
{
    *tree = (struct ast){0};
}

void ast_dispose(struct ast *tree)
{
    free(tree->nodes);
    ast_init(tree);
}

const struct ast_node *ast_get(const struct ast *tree, ast_id id)
{
    if (!tree || id == AST_INVALID_ID || id > tree->count)
        return NULL;
    return &tree->nodes[id - 1];
}

enum ast_status ast_link_argument(struct ast *tree, ast_id last, ast_id next)
{
    const struct ast_node *tail = ast_get(tree, last);
    const struct ast_node *arg = ast_get(tree, next);
    if (!tail || !arg || last >= next || tail->next_argument || arg->next_argument)
        return AST_INVALID_ARGUMENT;
    tree->nodes[last - 1].next_argument = next;
    return AST_SUCCESS;
}

static bool grow(struct ast *tree)
{
    const size_t limit = SIZE_MAX / sizeof *tree->nodes;
    if (tree->capacity > limit / 2)
        return false;
    size_t capacity = tree->capacity ? tree->capacity * 2 : 8;
    struct ast_node *nodes = realloc(tree->nodes, capacity * sizeof *nodes);
    if (!nodes)
        return false;
    tree->nodes = nodes;
    tree->capacity = capacity;
    return true;
}

enum ast_status ast_add_leaf(struct ast *tree, const struct token *token, ast_id *out)
{
    if (!out)
        return AST_INVALID_ARGUMENT;
    *out = AST_INVALID_ID;
    if (!tree || !token)
        return AST_INVALID_ARGUMENT;

    enum ast_kind kind;
    switch (token->type)
    {
    case TOKEN_IDENTIFIER:
        kind = AST_IDENTIFIER;
        break;
    case TOKEN_INTEGER:
        kind = AST_INTEGER;
        break;
    case TOKEN_FLOAT:
        kind = AST_FLOAT;
        break;
    case TOKEN_STRING:
        kind = AST_STRING;
        break;
    case TOKEN_CHARACTER:
        kind = AST_CHARACTER;
        break;
    case TOKEN_KW_TRUE:
        kind = AST_TRUE;
        break;
    case TOKEN_KW_FALSE:
        kind = AST_FALSE;
        break;
    default:
        return AST_UNSUPPORTED_TOKEN;
    }

    return ast_append(tree, (struct ast_node){.kind = kind, .span = token->span}, out);
}

enum ast_status ast_append(struct ast *tree, struct ast_node node, ast_id *out)
{
    if (!out)
        return AST_INVALID_ARGUMENT;
    *out = AST_INVALID_ID;
    if (!tree)
        return AST_INVALID_ARGUMENT;
    if (tree->count == tree->capacity && !grow(tree))
        return AST_ALLOCATION_ERROR;
    tree->nodes[tree->count] = node;
    *out = ++tree->count;
    return AST_SUCCESS;
}
