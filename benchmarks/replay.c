/* Compile only the parser a second time. Its token supplier reads the
 * already classified stream, including the original spans and EOF. */
#include <stdio.h>
#define lexer_next_token replay_next
#define parser_advance replay_advance
#define parser_peek replay_peek
#define parser_parse_leaf replay_leaf
#define parser_parse_expression replay_expression
#define parser_parse_source replay_source
#define parser_recover_source replay_recover
#include "../compiler/frontend/parser/parser.c"

int replay_next(struct lexer *cursor, struct token *token, struct lexer_diagnostic *diagnostic)
{
    (void)diagnostic;
    if (cursor->position.offset >= cursor->length)
        return LEXER_LEXICAL_ERROR;
    const struct token *stream = (const struct token *)(const void *)cursor->source;
    *token = stream[cursor->position.offset++];
    return token->type == TOKEN_EOF ? EOF : 0;
}
