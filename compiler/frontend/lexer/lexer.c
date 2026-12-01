#include "lexer.h"
#include <stddef.h>
#include <stdio.h>

/* Read a byte without advancing position. A non-null source must provide at
 * least length readable bytes. Returns the unsigned byte value, or EOF for a
 * null source or position >= length. Include <stdio.h> when comparing with EOF. */
int lexer_peek(const char *source, size_t length, size_t position)
{
    if (source == NULL || position >= length)
    {
        return EOF;
    }

    return (unsigned char)source[position];
}

/* Return the current unsigned byte value and advance *position by one.
 * A non-null source must provide at least length readable bytes; a non-null
 * position must point to a valid writable size_t. Returns EOF for a null source,
 * null position, or *position >= length, leaving the position unchanged. */
int lexer_advance(const char *source, size_t length, size_t *position)
{
    if (position == NULL || source == NULL || *position >= length)
    {
        return EOF;
    }

    return lexer_peek(source, length, (*position)++);
}
