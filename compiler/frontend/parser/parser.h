

#ifndef ARKEN_PARSER_H
#define ARKEN_PARSER_H

#include "../ast/ast.h"

enum parser_status
{
    PARSER_SUCCESS = 0,
    PARSER_INVALID_ARGUMENT,
    PARSER_LEXICAL_ERROR,
    PARSER_SYNTAX_ERROR,
    PARSER_INTERNAL_ERROR,
    PARSER_ALLOCATION_ERROR,
    PARSER_NESTING_ERROR
};

struct parser
{
    struct lexer lexer;
    struct token current_token;
    struct token previous_token;
    struct lexer_diagnostic lexer_diagnostic;
    bool primed;
    bool recovered; /* A successful suffix cannot validate the original source. */
    enum parser_status first_error;
    struct source_span error_span;
};

/* NULL for a null parser. EOF is a valid current token. */
const struct token *parser_peek(const struct parser *parser);
/* Invalid lexer state (including a null source) is an internal error. */
enum parser_status parser_advance(struct parser *parser);

/* Zero-initialize the parser, set its lexer and prime once with parser_advance.
 * Consume one unparenthesized primary. On success the next token (possibly EOF)
 * is current. On failure no leaf is published and a supplied output is zero.
 * Source and allocation failures stop the cursor at its first diagnostic. */
enum parser_status parser_parse_leaf(struct parser *parser, struct ast *tree, ast_id *out);

#define PARSER_MAX_NESTING 128

/* Same cursor contract as parser_parse_leaf. Roll back all new nodes on failure. */
enum parser_status parser_parse_expression(struct parser *parser, struct ast *tree, ast_id *out);

/* Parse through EOF. On failure roll back the source and retain the first error. */
enum parser_status parser_parse_source(struct parser *parser, struct ast *tree, ast_id *out);

/* Explicitly discard a syntax error and skip at least one token unless at EOF.
 * Stop at a possible function start or EOF. Other failures remain sticky. */
enum parser_status parser_recover_source(struct parser *parser);

#endif
