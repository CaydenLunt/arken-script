#ifndef ARKEN_LEXER_H
#define ARKEN_LEXER_H

#include <stddef.h>

/* Read a byte without advancing position. A non-null source must provide at
 * least length readable bytes. Returns the unsigned byte value, or EOF for a
 * null source or position >= length. Include <stdio.h> when comparing with EOF. */
int lexer_peek(const char *source, size_t length, size_t position);

#endif
