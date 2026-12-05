#ifndef ARKEN_LEXER_H
#define ARKEN_LEXER_H

#include <stdbool.h>
#include <stddef.h>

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
    size_t position;
    size_t line;
    size_t column;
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
    const char *start;
    size_t length;
    size_t line;
    size_t column;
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
 * Return 0 after consuming that byte; EOF emits TOKEN_EOF with length zero
 * and start at source + length, with value zero. Position == length is EOF;
 * trailing whitespace is consumed. Repeated EOF calls produce the same token.
 * Check order: null lexer -> INVALID_ARGUMENT; null source -> INVALID_SOURCE;
 * null token -> INVALID_ARGUMENT; position > length -> OUT_OF_BOUNDS.
 * Coordinate overflow also returns OUT_OF_BOUNDS. Errors leave both objects
 * unchanged, including whitespace consumed before an overflow is detected.
 * Token start borrows the source buffer, which must outlive its use.
 * Initialize line/column to 1 at the start of a source. Each consumed LF advances
 * line and resets column to 1; every other byte (including CR and tab) advances
 * column by one. Tokens record coordinates before their byte is consumed.
 * These are byte coordinates, not Unicode or display columns. Callers resuming
 * at a nonzero position must supply the corresponding coordinates.
 * Non-null lexer/token pointers must be valid writable objects, and source
 * must provide length readable bytes. No token classification is implemented. */
int lexer_next_token(
    struct lexer *lexer,
    struct token *token);
#endif
