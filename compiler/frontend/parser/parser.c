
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

/* Advances the parser to the next token. Returns PARSER_SUCCESS on success, or an error code on
 * failure. */
enum parser_status parser_advance(struct parser *parser)
{
    if (parser == NULL)
    {
        return PARSER_INVALID_ARGUMENT;
    }

    struct token next_token;
    int status = lexer_next_token(&parser->lexer, &next_token, &parser->lexer_diagnostic);

    switch (status)
    {
    case 0:
    case EOF:
        parser->previous_token = parser->current_token;
        parser->current_token = next_token;
        return PARSER_SUCCESS;

    case LEXER_LEXICAL_ERROR:
        return PARSER_LEXICAL_ERROR;

    default:
        return PARSER_INTERNAL_ERROR;
    }
}
