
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
