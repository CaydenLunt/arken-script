#ifndef ARKEN_LEXER_H
#define ARKEN_LEXER_H

#include <stdbool.h>
#include <stddef.h>
#include "../common/source.h"

#define LEXER_INVALID_SOURCE (-2)
#define LEXER_OUT_OF_BOUNDS (-3)
#define LEXER_INVALID_ARGUMENT (-4)

/* Peek, advance and lookahead return an unsigned byte (0-255), or a negative
 * status. Match returns 1/0 or a negative status as documented below.
 * Check order: null source -> LEXER_INVALID_SOURCE; null position pointer
 * (advance, match and skip) -> LEXER_INVALID_ARGUMENT; current position >= length -> EOF;
 * lookahead outside the buffer (peek_n_ahead only) -> LEXER_OUT_OF_BOUNDS.
 * A non-null source must provide at least length readable bytes. Other invalid
 * pointers cannot be detected. Errors leave caller state unchanged. EOF also
 * leaves state unchanged except when skip consumes trailing whitespace.
 * Include <stdio.h> when comparing with EOF. */

struct lexer
{
    const char *source;
    size_t length;
    uint32_t source_id;
    struct source_position position;
};

enum token_type
{
    TOKEN_EOF,
    TOKEN_UNKNOWN,
    TOKEN_IDENTIFIER,
    TOKEN_INTEGER,
    TOKEN_STRING,
    TOKEN_PLUS,
    TOKEN_MINUS,
    TOKEN_ASSIGN,
    TOKEN_SEMICOLON,
    TOKEN_LEFT_PAREN,
    TOKEN_RIGHT_PAREN,
    TOKEN_CHARACTER
};
struct token
{
    enum token_type type;
    struct source_span span;
    unsigned char value;
};

/* Read the current byte without advancing position. */
int lexer_peek(
    const char *source,
    size_t length,
    size_t position);

/* Read the current byte and increment *position only on success.
 * A non-null position must point to a valid writable size_t. */
int lexer_advance(
    const char *source,
    size_t length,
    size_t *position);

/* Read n bytes ahead without advancing; zero n reads the current byte.
 * After validating position < length, check n >= length - position before
 * addition to prevent overflow. */
int lexer_peek_n_ahead(
    const char *source,
    size_t length,
    size_t position,
    size_t n);

/* Match the expected byte; advance once only on a match.
 * Return 1 on match, 0 on mismatch, EOF at/beyond length, or a negative error.
 * A non-null position must point to a valid writable size_t.
 * Mismatch, EOF and errors leave the offset unchanged. Compare with 1 explicitly;
 * negative statuses are nonzero too. */
int lexer_match(
    const char *source,
    size_t length,
    size_t *position,
    unsigned char expected);

/* True only for ASCII space (0x20) and 0x09-0x0D; false for all other integers. */
bool lexer_is_whitespace(
    int character);

/* Skip consecutive ASCII whitespace within length and return the next unsigned
 * byte without consuming it, or EOF. A non-null position must be writable.
 * Null source takes precedence over null position; errors leave state unchanged.
 * An initial offset >= length is unchanged. Consuming trailing whitespace
 * advances to length and returns EOF. Embedded zero is a non-whitespace byte. */
int lexer_skip_whitespace(
    const char *source,
    size_t length,
    size_t *position);

/* Skip ASCII whitespace, then emit one byte as TOKEN_CHARACTER with its value.
 * Return 0 after consuming that byte; EOF emits TOKEN_EOF with an empty span
 * at source length and value zero. Position offset == length is EOF;
 * trailing whitespace is consumed. Repeated EOF calls produce the same token.
 * Check order: null lexer -> INVALID_ARGUMENT; null source -> INVALID_SOURCE;
 * null token -> INVALID_ARGUMENT; position.offset > length -> OUT_OF_BOUNDS.
 * Coordinate overflow also returns OUT_OF_BOUNDS. Errors leave both objects
 * unchanged, including whitespace consumed before an overflow is detected.
 * Lexer source is borrowed and immutable; retain it during lexing and any later
 * text lookup. Tokens own no buffer pointers. See source.h for ID lifetimes.
 * Initialize position to {0, 1, 1} and assign source_id before reading tokens.
 * Each consumed LF advances
 * line and resets column to 1; every other byte (including CR and tab) advances
 * column by one. Token span.start is after skipped whitespace; span.end is
 * after the emitted byte. Both equal the final position for EOF. Token byte
 * length is span.end.offset - span.start.offset; text is resolved by source_id.
 * These are byte coordinates, not Unicode or display columns. Callers resuming
 * at a nonzero offset must supply the corresponding nonzero coordinates.
 * Non-null lexer/token pointers must be valid writable objects, and source
 * must provide length readable bytes. No token classification is implemented. */
int lexer_next_token(
    struct lexer *lexer,
    struct token *token);
#endif
