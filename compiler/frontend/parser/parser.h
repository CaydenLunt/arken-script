

#ifndef ARKEN_PARSER_H
#define ARKEN_PARSER_H

#include "../lexer/lexer.h"

enum parser_status
{
    PARSER_SUCCESS = 0,
    PARSER_INVALID_ARGUMENT,
    PARSER_LEXICAL_ERROR,
    PARSER_SYNTAX_ERROR,
    PARSER_INTERNAL_ERROR
};

struct parser
{
    struct lexer lexer;
    struct token current_token;
    struct token previous_token;
    struct lexer_diagnostic lexer_diagnostic;
};

/* NULL for a null parser. EOF is a valid current token. */
const struct token *parser_peek(const struct parser *parser);
/* Invalid lexer state (including a null source) is an internal error. */
enum parser_status parser_advance(struct parser *parser);

#endif
