
#include "parser.h"
#include <stdio.h>

/* Returns a pointer to the current token without advancing the parser. */
const struct token *parser_peek(const struct parser *parser)
{
    if (parser == NULL)
    {
        return NULL;
    }

    return &parser->current_token;
}

static enum parser_status fail_at(struct parser *parser, enum parser_status status,
                                  struct source_span span)
{
    parser->first_error = status;
    parser->error_span = span;
    return status;
}

enum parser_status parser_advance(struct parser *parser)
{
    if (parser == NULL)
    {
        return PARSER_INVALID_ARGUMENT;
    }

    if (parser->first_error != PARSER_SUCCESS)
        return parser->first_error;

    struct token next_token;
    int status = lexer_next_token(&parser->lexer, &next_token, &parser->lexer_diagnostic);

    switch (status)
    {
    case 0:
    case EOF:
        parser->previous_token = parser->current_token;
        parser->current_token = next_token;
        parser->primed = true;
        return PARSER_SUCCESS;

    case LEXER_LEXICAL_ERROR:
        return fail_at(parser, PARSER_LEXICAL_ERROR, parser->lexer_diagnostic.span);

    default:
        return fail_at(parser, PARSER_INTERNAL_ERROR, parser->current_token.span);
    }
}

enum parser_status parser_parse_leaf(struct parser *parser, struct ast *tree, ast_id *out)
{
    if (!out)
        return PARSER_INVALID_ARGUMENT;
    *out = AST_INVALID_ID;
    if (!parser || !tree)
        return PARSER_INVALID_ARGUMENT;
    if (parser->first_error != PARSER_SUCCESS)
        return parser->first_error;
    if (!parser->primed)
        return PARSER_INVALID_ARGUMENT;

    ast_id id;
    enum ast_status result = ast_add_leaf(tree, parser_peek(parser), &id);
    if (result == AST_UNSUPPORTED_TOKEN)
        return fail_at(parser, PARSER_SYNTAX_ERROR, parser->current_token.span);
    if (result == AST_ALLOCATION_ERROR)
        return fail_at(parser, PARSER_ALLOCATION_ERROR, parser->current_token.span);
    if (result != AST_SUCCESS)
        return fail_at(parser, PARSER_INTERNAL_ERROR, parser->current_token.span);

    enum parser_status status = parser_advance(parser);
    if (status != PARSER_SUCCESS)
    {
        /* Only this unpublished leaf was appended. Keep any grown capacity. */
        --tree->count;
        return status;
    }
    *out = id;
    return PARSER_SUCCESS;
}

static bool consume(struct parser *p, enum token_type type)
{
    if (p->current_token.type != type)
    {
        fail_at(p, PARSER_SYNTAX_ERROR, p->current_token.span);
        return false;
    }
    return parser_advance(p) == PARSER_SUCCESS;
}

static ast_id append_node(struct parser *p, struct ast *tree, struct ast_node node)
{
    ast_id id;
    if (ast_append(tree, node, &id) != AST_SUCCESS)
        fail_at(p, PARSER_ALLOCATION_ERROR, node.span);
    return id;
}

static ast_id expression(struct parser *p, struct ast *tree, unsigned depth);
static ast_id unary(struct parser *p, struct ast *tree, unsigned depth);

/* Pass depth by value so siblings inherit the same budget on every exit. */
static ast_id descend(struct parser *p, struct ast *tree, unsigned depth,
                      ast_id (*parse)(struct parser *, struct ast *, unsigned))
{
    if (depth >= PARSER_MAX_NESTING)
    {
        fail_at(p, PARSER_NESTING_ERROR, p->current_token.span);
        return AST_INVALID_ID;
    }
    return parse(p, tree, depth + 1);
}

static ast_id primary(struct parser *p, struct ast *tree, unsigned depth)
{
    if (p->current_token.type != TOKEN_LEFT_PAREN)
    {
        ast_id leaf;
        parser_parse_leaf(p, tree, &leaf);
        return leaf;
    }

    struct ast_node group = {.kind = AST_GROUP, .span = p->current_token.span};
    if (parser_advance(p) != PARSER_SUCCESS)
        return AST_INVALID_ID;
    group.inner = descend(p, tree, depth, expression);
    if (!group.inner || !consume(p, TOKEN_RIGHT_PAREN))
        return AST_INVALID_ID;
    group.span.end = p->previous_token.span.end;
    return append_node(p, tree, group);
}

static bool arguments(struct parser *p, struct ast *tree, unsigned depth, ast_id *first)
{
    if (p->current_token.type == TOKEN_RIGHT_PAREN)
        return true;

    ast_id last = AST_INVALID_ID;
    for (;;)
    {
        ast_id arg = descend(p, tree, depth, expression);
        if (!arg)
            return false;
        /* Link only unpublished roots. Parsing an argument may move storage. */
        if (last)
            tree->nodes[last - 1].next_argument = arg;
        else
            *first = arg;
        last = arg;
        if (p->current_token.type != TOKEN_COMMA)
            return true;
        if (parser_advance(p) != PARSER_SUCCESS)
            return false;
    }
}

static ast_id postfix(struct parser *p, struct ast *tree, unsigned depth)
{
    ast_id base = primary(p, tree, depth);
    while (base)
    {
        struct ast_node node = {.span = ast_get(tree, base)->span};
        switch (p->current_token.type)
        {
        case TOKEN_DOT:
            node.kind = AST_MEMBER;
            node.member.base = base;
            if (parser_advance(p) != PARSER_SUCCESS)
                return AST_INVALID_ID;
            node.member.name = p->current_token.span;
            if (!consume(p, TOKEN_IDENTIFIER))
                return AST_INVALID_ID;
            break;
        case TOKEN_LEFT_BRACKET:
            node.kind = AST_INDEX;
            node.index.base = base;
            if (parser_advance(p) != PARSER_SUCCESS)
                return AST_INVALID_ID;
            node.index.subscript = descend(p, tree, depth, expression);
            if (!node.index.subscript || !consume(p, TOKEN_RIGHT_BRACKET))
                return AST_INVALID_ID;
            break;
        case TOKEN_LEFT_PAREN:
            node.kind = AST_CALL;
            node.call.callee = base;
            if (parser_advance(p) != PARSER_SUCCESS ||
                !arguments(p, tree, depth, &node.call.first_argument) ||
                !consume(p, TOKEN_RIGHT_PAREN))
                return AST_INVALID_ID;
            break;
        default:
            return base;
        }
        node.span.end = p->previous_token.span.end;
        base = append_node(p, tree, node);
    }
    return AST_INVALID_ID;
}

static ast_id unary(struct parser *p, struct ast *tree, unsigned depth)
{
    struct token op = p->current_token;
    if (op.type != TOKEN_NOT && op.type != TOKEN_PLUS && op.type != TOKEN_MINUS)
        return postfix(p, tree, depth);
    if (parser_advance(p) != PARSER_SUCCESS)
        return AST_INVALID_ID;
    ast_id operand = descend(p, tree, depth, unary);
    if (!operand)
        return AST_INVALID_ID;
    struct ast_node node = {.kind = AST_UNARY, .span = op.span, .unary = {op, operand}};
    node.span.end = ast_get(tree, operand)->span.end;
    return append_node(p, tree, node);
}

static ast_id expression(struct parser *p, struct ast *tree, unsigned depth)
{
    return unary(p, tree, depth);
}

enum parser_status parser_parse_expression(struct parser *parser, struct ast *tree, ast_id *out)
{
    if (!out)
        return PARSER_INVALID_ARGUMENT;
    *out = AST_INVALID_ID;
    if (!parser || !tree)
        return PARSER_INVALID_ARGUMENT;
    if (parser->first_error != PARSER_SUCCESS)
        return parser->first_error;
    if (!parser->primed)
        return PARSER_INVALID_ARGUMENT;

    size_t checkpoint = tree->count;
    *out = expression(parser, tree, 0);
    if (!*out)
        tree->count = checkpoint;
    return parser->first_error;
}
