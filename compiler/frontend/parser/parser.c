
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
        if (!last)
            *first = arg;
        else if (ast_link_argument(tree, last, arg) != AST_SUCCESS)
        {
            fail_at(p, PARSER_INTERNAL_ERROR, ast_get(tree, arg)->span);
            return false;
        }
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

/* RFC 0002 section 3, weakest first. Zero also stops at assignment. */
static unsigned precedence(enum token_type type)
{
    switch (type)
    {
    case TOKEN_OR:
        return 1;
    case TOKEN_AND:
        return 2;
    case TOKEN_EQUAL:
    case TOKEN_NOT_EQUAL:
        return 3;
    case TOKEN_LESS:
    case TOKEN_LESS_EQUAL:
    case TOKEN_GREATER:
    case TOKEN_GREATER_EQUAL:
        return 4;
    case TOKEN_PLUS:
    case TOKEN_MINUS:
        return 5;
    case TOKEN_STAR:
    case TOKEN_SLASH:
    case TOKEN_PERCENT:
        return 6;
    default:
        return 0;
    }
}

static ast_id binary(struct parser *p, struct ast *tree, unsigned depth, unsigned minimum)
{
    ast_id left = unary(p, tree, depth);
    while (left)
    {
        struct token op = p->current_token;
        unsigned level = precedence(op.type);
        if (level < minimum)
            break;
        if (parser_advance(p) != PARSER_SUCCESS)
            return AST_INVALID_ID;

        /* Only tighter operators recurse (at most six levels). Equal precedence
         * stays in this loop, so chains associate left without consuming depth. */
        ast_id right = binary(p, tree, depth, level + 1);
        if (!right)
            return AST_INVALID_ID;
        struct ast_node node = {
            .kind = AST_BINARY, .span = ast_get(tree, left)->span, .binary = {op, left, right}};
        node.span.end = ast_get(tree, right)->span.end;
        left = append_node(p, tree, node);
    }
    return left;
}

static ast_id expression(struct parser *p, struct ast *tree, unsigned depth)
{
    return binary(p, tree, depth, 1);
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

static bool value_type(enum token_type type)
{
    switch (type)
    {
    case TOKEN_KW_INT8:
    case TOKEN_KW_INT16:
    case TOKEN_KW_INT32:
    case TOKEN_KW_INT64:
    case TOKEN_KW_UINT8:
    case TOKEN_KW_UINT16:
    case TOKEN_KW_UINT32:
    case TOKEN_KW_UINT64:
    case TOKEN_KW_FLOAT32:
    case TOKEN_KW_FLOAT64:
    case TOKEN_KW_CHAR:
    case TOKEN_KW_BOOL:
    case TOKEN_KW_STRING:
        return true;
    default:
        return false;
    }
}

static ast_id syntax_error(struct parser *p)
{
    fail_at(p, PARSER_SYNTAX_ERROR, p->current_token.span);
    return AST_INVALID_ID;
}

static ast_id finish(struct parser *p, struct ast *tree, struct ast_node node)
{
    node.span.end = p->previous_token.span.end;
    return append_node(p, tree, node);
}

/* All links are between unpublished nodes since the source checkpoint. */
static void link_item(struct ast *tree, ast_id *first, ast_id *last, ast_id item)
{
    if (*last)
        tree->nodes[*last - 1].next = item;
    else
        *first = item;
    *last = item;
}

static ast_id statement(struct parser *p, struct ast *tree, unsigned depth);

static ast_id block(struct parser *p, struct ast *tree, unsigned depth)
{
    struct ast_node node = {.kind = AST_BLOCK, .span = p->current_token.span};
    if (!consume(p, TOKEN_LEFT_BRACE))
        return 0;
    ast_id last = 0;
    while (p->current_token.type != TOKEN_RIGHT_BRACE)
    {
        if (p->current_token.type == TOKEN_EOF)
            return syntax_error(p);
        ast_id item = descend(p, tree, depth, statement);
        if (!item)
            return 0;
        link_item(tree, &node.first, &last, item);
    }
    if (!consume(p, TOKEN_RIGHT_BRACE))
        return 0;
    return finish(p, tree, node);
}

/* The same clause can stand alone or appear inside a for header. */
static ast_id clause(struct parser *p, struct ast *tree, unsigned depth, bool allow_local,
                     bool terminated)
{
    struct token start = p->current_token;
    struct ast_node node = {.span = start.span};
    if (allow_local && (value_type(start.type) || start.type == TOKEN_KW_VAR))
    {
        node.kind = AST_LOCAL;
        node.binding.type = start;
        if (parser_advance(p) != PARSER_SUCCESS)
            return 0;
        node.binding.name = p->current_token.span;
        if (!consume(p, TOKEN_IDENTIFIER))
            return 0;
        if (start.type == TOKEN_KW_VAR || p->current_token.type == TOKEN_ASSIGN)
        {
            if (!consume(p, TOKEN_ASSIGN))
                return 0;
            node.binding.initializer = expression(p, tree, depth);
            if (!node.binding.initializer)
                return 0;
        }
    }
    else
    {
        node.kind = AST_SIMPLE;
        node.simple.left = expression(p, tree, depth);
        if (!node.simple.left)
            return 0;
        if (p->current_token.type == TOKEN_ASSIGN)
        {
            if (!consume(p, TOKEN_ASSIGN))
                return 0;
            node.simple.right = expression(p, tree, depth);
            if (!node.simple.right)
                return 0;
        }
    }
    if (terminated && !consume(p, TOKEN_SEMICOLON))
        return 0;
    return finish(p, tree, node);
}

static ast_id control(struct parser *p, struct ast *tree, unsigned depth)
{
    enum token_type type = p->current_token.type;
    struct ast_node node = {.span = p->current_token.span};
    node.kind = type == TOKEN_KW_FOR ? AST_FOR : type == TOKEN_KW_IF ? AST_IF : AST_WHILE;
    if (!consume(p, type) || !consume(p, TOKEN_LEFT_PAREN))
        return 0;
    if (node.kind == AST_FOR)
    {
        if (p->current_token.type != TOKEN_SEMICOLON)
        {
            node.control.init = clause(p, tree, depth, true, false);
            if (!node.control.init)
                return 0;
        }
        if (!consume(p, TOKEN_SEMICOLON))
            return 0;
    }
    if (node.kind != AST_FOR || p->current_token.type != TOKEN_SEMICOLON)
    {
        node.control.condition = expression(p, tree, depth);
        if (!node.control.condition)
            return 0;
    }
    if (node.kind == AST_FOR)
    {
        if (!consume(p, TOKEN_SEMICOLON))
            return 0;
        if (p->current_token.type != TOKEN_RIGHT_PAREN)
        {
            node.control.update = clause(p, tree, depth, false, false);
            if (!node.control.update)
                return 0;
        }
    }
    if (!consume(p, TOKEN_RIGHT_PAREN))
        return 0;
    node.control.body = block(p, tree, depth);
    if (!node.control.body)
        return 0;
    if (node.kind == AST_IF && p->current_token.type == TOKEN_KW_ELSE)
    {
        if (!consume(p, TOKEN_KW_ELSE))
            return 0;
        node.control.alternative = p->current_token.type == TOKEN_KW_IF
                                       ? descend(p, tree, depth, control)
                                       : block(p, tree, depth);
        if (!node.control.alternative)
            return 0;
    }
    return finish(p, tree, node);
}

static ast_id statement(struct parser *p, struct ast *tree, unsigned depth)
{
    struct ast_node node = {.span = p->current_token.span};
    switch (p->current_token.type)
    {
    case TOKEN_LEFT_BRACE:
        return block(p, tree, depth);
    case TOKEN_KW_IF:
    case TOKEN_KW_FOR:
    case TOKEN_KW_WHILE:
        return control(p, tree, depth);
    case TOKEN_KW_RETURN:
        node.kind = AST_RETURN;
        break;
    case TOKEN_KW_BREAK:
        node.kind = AST_BREAK;
        break;
    case TOKEN_KW_CONTINUE:
        node.kind = AST_CONTINUE;
        break;
    default:
        return clause(p, tree, depth, true, true);
    }
    if (parser_advance(p) != PARSER_SUCCESS)
        return 0;
    if (node.kind == AST_RETURN && p->current_token.type != TOKEN_SEMICOLON)
    {
        node.inner = expression(p, tree, depth);
        if (!node.inner)
            return 0;
    }
    if (!consume(p, TOKEN_SEMICOLON))
        return 0;
    return finish(p, tree, node);
}

static ast_id function_decl(struct parser *p, struct ast *tree)
{
    struct ast_node node = {.kind = AST_FUNCTION, .span = p->current_token.span};
    node.function.type = p->current_token;
    if (!value_type(p->current_token.type) && p->current_token.type != TOKEN_KW_VOID)
        return syntax_error(p);
    if (parser_advance(p) != PARSER_SUCCESS)
        return 0;
    node.function.name = p->current_token.span;
    if (!consume(p, TOKEN_IDENTIFIER) || !consume(p, TOKEN_LEFT_PAREN))
        return 0;
    ast_id last = 0;
    if (p->current_token.type != TOKEN_RIGHT_PAREN)
    {
        for (;;)
        {
            struct ast_node param = {.kind = AST_PARAMETER, .span = p->current_token.span};
            param.binding.type = p->current_token;
            if (!value_type(p->current_token.type))
                return syntax_error(p);
            if (parser_advance(p) != PARSER_SUCCESS)
                return 0;
            param.binding.name = p->current_token.span;
            if (!consume(p, TOKEN_IDENTIFIER))
                return 0;
            ast_id item = finish(p, tree, param);
            if (!item)
                return 0;
            link_item(tree, &node.function.parameters, &last, item);
            if (p->current_token.type != TOKEN_COMMA)
                break;
            if (!consume(p, TOKEN_COMMA))
                return 0;
        }
    }
    if (!consume(p, TOKEN_RIGHT_PAREN))
        return 0;
    node.function.body = block(p, tree, 0);
    if (!node.function.body)
        return 0;
    return finish(p, tree, node);
}

enum parser_status parser_parse_source(struct parser *p, struct ast *tree, ast_id *out)
{
    if (!out)
        return PARSER_INVALID_ARGUMENT;
    *out = 0;
    if (!p || !tree)
        return PARSER_INVALID_ARGUMENT;
    if (p->first_error)
        return p->first_error;
    if (!p->primed)
        return PARSER_INVALID_ARGUMENT;
    size_t checkpoint = tree->count;
    struct ast_node node = {.kind = AST_SOURCE, .span = p->current_token.span};
    ast_id last = 0;
    while (p->current_token.type != TOKEN_EOF)
    {
        ast_id item = function_decl(p, tree);
        if (!item)
            break;
        link_item(tree, &node.first, &last, item);
    }
    if (!p->first_error)
    {
        node.span.end = p->current_token.span.end;
        *out = append_node(p, tree, node);
    }
    if (!*out)
        tree->count = checkpoint;
    return p->first_error;
}

enum parser_status parser_recover_source(struct parser *p)
{
    if (!p || !p->primed)
        return PARSER_INVALID_ARGUMENT;
    if (p->first_error != PARSER_SYNTAX_ERROR)
        return p->first_error;
    p->recovered = true;
    p->first_error = PARSER_SUCCESS;
    while (p->current_token.type != TOKEN_EOF)
    {
        if (parser_advance(p) != PARSER_SUCCESS)
            break;
        if (value_type(p->current_token.type) || p->current_token.type == TOKEN_KW_VOID)
            break;
    }
    return p->first_error;
}
