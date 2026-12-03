#include "lexer.h"
#include <stdio.h>

static const int error_map[] = {
    [2] = LEXER_INVALID_SOURCE,   // -(-2)
    [3] = LEXER_OUT_OF_BOUNDS,    // -(-3)
    [4] = LEXER_INVALID_ARGUMENT, // -(-4)
};

/* Zero-distance lookahead shares all source and bounds checks. */
int lexer_peek(const char *source, size_t length, size_t position)
{
    return lexer_peek_n_ahead(source, length, position, 0);
}

/* Reject null pointers before dereferencing; advance only after a byte is read.
 * Non-null pointer validity remains the caller's responsibility. */
int lexer_advance(const char *source, size_t length, size_t *position)
{
    int result;

    if (source == NULL)
    {
        return LEXER_INVALID_SOURCE;
    }
    if (position == NULL)
    {
        return LEXER_INVALID_ARGUMENT;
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
    if (source == NULL)
    {
        return LEXER_INVALID_SOURCE;
    }

    if (position == NULL)
    {
        return LEXER_INVALID_ARGUMENT;
    }

    int current = lexer_peek(source, length, *position);

    if (current < 0)
    {
        // I anticipate a number of standardized errors
        // so I am using a map so that we can easily maintain
        // and add new errors.
        switch (current)
        {
        case EOF:
            return EOF;
        default:
            return error_map[-current];
        }
    }

    if (current == expected)
    {
        ++*position;
        return 1;
    }
    return 0;
}
