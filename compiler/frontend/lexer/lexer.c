#include "lexer.h"
#include <stdio.h>

/* Validate pointer arguments in source-first order without dereferencing them. */
static inline int lexer_validate_arguments(const char *source, const size_t *position)
{
    if (source == NULL) return LEXER_INVALID_SOURCE;
    if (position == NULL) return LEXER_INVALID_ARGUMENT;
    return 0;
}

/* Zero-distance lookahead shares all source and bounds checks. */
int lexer_peek(const char *source, size_t length, size_t position)
{
    return lexer_peek_n_ahead(source, length, position, 0);
}

/* Reject null pointers before dereferencing; advance only after a byte is read.
 * Non-null pointer validity remains the caller's responsibility. */
int lexer_advance(const char *source, size_t length, size_t *position)
{
    int result = lexer_validate_arguments(source, position);
    if (result < 0)
    {
        return result;
    }

    result = lexer_peek(source, length, *position);
    if (result >= 0)
    {
        ++*position;
    }
    return result;
}

/* Shared byte reader: validate before adding offsets or accessing the buffer.
 * Return contracts and check precedence are documented in lexer.h. */
int lexer_peek_n_ahead(const char *source, size_t length, size_t position, size_t n)
{
    if (source == NULL)
    {
        return LEXER_INVALID_SOURCE;
    }
    if (position >= length)
    {
        return EOF;
    }
    if (n >= length - position)
    {
        return LEXER_OUT_OF_BOUNDS;
    }

    return (unsigned char)source[position + n];
}

int lexer_match(const char *source, size_t length, size_t *position, unsigned char expected)
{
    int current = lexer_validate_arguments(source, position);
    if (current < 0)
    {
        return current;
    }

    current = lexer_peek(source, length, *position);

    if (current < 0)
    {
        return current;
    }

    if (current == expected)
    {
        ++*position;
        return 1;
    }
    return 0;
}

bool lexer_is_whitespace(int character)
{
    return character == 0x20 ||
           (character >= 0x09 && character <= 0x0D);
}

int lexer_skip_whitespace(const char *source, size_t length, size_t *position)
{
    int result = lexer_validate_arguments(source, position);
    if (result < 0)
    {
        return result;
    }

    size_t cursor = *position;

    while (cursor < length &&
           lexer_is_whitespace((unsigned char)source[cursor]))
    {
        ++cursor;
    }

    *position = cursor;

    return lexer_peek(source, length, cursor);
}

/* Stateful byte consumption; the public byte helpers intentionally track only
 * offsets. Call on a working copy so a later failure can leave state unchanged. */
static int lexer_advance_state(struct lexer *lexer)
{
    int result = lexer_peek(lexer->source, lexer->length, lexer->position);
    if (result < 0)
    {
        return result;
    }
    if ((result == '\n' && lexer->line == (size_t)-1) ||
        (result != '\n' && lexer->column == (size_t)-1))
    {
        return LEXER_OUT_OF_BOUNDS;
    }
    result = lexer_advance(lexer->source, lexer->length, &lexer->position);
    if (result < 0)
    {
        return result;
    }
    if (result == '\n')
    {
        ++lexer->line;
        lexer->column = 1;
    }
    else
    {
        ++lexer->column;
    }
    return result;
}

int lexer_next_token(struct lexer *lexer, struct token *token)
{
    if (lexer == NULL)
    {
        return LEXER_INVALID_ARGUMENT;
    }
    if (lexer->source == NULL)
    {
        return LEXER_INVALID_SOURCE;
    }
    if (token == NULL)
    {
        return LEXER_INVALID_ARGUMENT;
    }

    if (lexer->position > lexer->length)
    {
        return LEXER_OUT_OF_BOUNDS;
    }

    struct lexer next = *lexer;
    int result = lexer_peek(next.source, next.length, next.position);
    while (lexer_is_whitespace(result))
    {
        result = lexer_advance_state(&next);
        if (result < 0)
        {
            return result;
        }
        result = lexer_peek(next.source, next.length, next.position);
    }
    if (result < 0 && result != EOF)
    {
        return result;
    }

    struct token output;
    output.type = result == EOF ? TOKEN_EOF : TOKEN_CHARACTER;
    output.start = next.source + next.position;
    output.length = result == EOF ? 0 : 1;
    output.line = next.line;
    output.column = next.column;
    output.value = result == EOF ? 0 : (unsigned char)result;
    if (result != EOF)
    {
        result = lexer_advance_state(&next);
        if (result < 0)
        {
            return result;
        }
    }
    *lexer = next;
    *token = output;
    return result == EOF ? EOF : 0;
}
