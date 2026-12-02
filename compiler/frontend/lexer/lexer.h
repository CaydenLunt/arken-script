#ifndef ARKEN_LEXER_H
#define ARKEN_LEXER_H

#include <stddef.h>

#define LEXER_INVALID_SOURCE  (-2)
#define LEXER_OUT_OF_BOUNDS   (-3)
#define LEXER_INVALID_ARGUMENT (-4)

/* Shared contract: return an unsigned byte (0-255), or a negative status.
 * Check order: null source -> LEXER_INVALID_SOURCE; null position pointer
 * (advance only) -> LEXER_INVALID_ARGUMENT; current position >= length -> EOF;
 * lookahead outside the buffer (peek_n_ahead only) -> LEXER_OUT_OF_BOUNDS.
 * A non-null source must provide at least length readable bytes. Other invalid
 * pointers cannot be detected. Errors and EOF leave caller state unchanged.
 * Include <stdio.h> when comparing with EOF. */

/* Read the current byte without advancing position. */
int lexer_peek(const char *source, size_t length, size_t position);

/* Read the current byte and increment *position only on success.
 * A non-null position must point to a valid writable size_t. */
int lexer_advance(const char *source, size_t length, size_t *position);

/* Read n bytes ahead without advancing; zero n reads the current byte.
 * After validating position < length, check n >= length - position before
 * addition to prevent overflow. */
int lexer_peek_n_ahead(const char *source, size_t length, size_t position, size_t n);
#endif
