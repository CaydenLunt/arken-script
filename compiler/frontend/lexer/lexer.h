#ifndef ARKEN_LEXER_H
#define ARKEN_LEXER_H

#include <stddef.h>

/* Read a byte without advancing position. A non-null source must provide at
 * least length readable bytes. Returns the unsigned byte value, or EOF for a
 * null source or position >= length. Include <stdio.h> when comparing with EOF. */
int lexer_peek(const char *source, size_t length, size_t position);

/* Return the current unsigned byte value and advance *position by one.
 * A non-null source must provide at least length readable bytes; a non-null
 * position must point to a valid writable size_t. Returns EOF for a null source,
 * null position, or *position >= length, leaving the position unchanged. */
int lexer_advance(const char *source, size_t length, size_t *position);

#endif
