#ifndef ARKEN_LEXER_H
#define ARKEN_LEXER_H

#include <stdbool.h>
#include <stddef.h>
#include "../common/source.h"

/* lexer.c checks that CHAR_BIT is 8 and EOF differs from every status below.
 * Keep results in int and compare with EOF from <stdio.h>, never a hardcoded -1.
 * Include any new negative status in the compile-time check. */
#define LEXER_INVALID_SOURCE (-2)
#define LEXER_OUT_OF_BOUNDS (-3)
#define LEXER_INVALID_ARGUMENT (-4)
#define LEXER_LEXICAL_ERROR (-5)
#define LEXER_UNSUPPORTED (-6)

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
    TOKEN_CHARACTER,
    TOKEN_FLOAT,
    TOKEN_STAR,
    TOKEN_SLASH,
    TOKEN_PERCENT,
    TOKEN_NOT,
    TOKEN_EQUAL,
    TOKEN_NOT_EQUAL,
    TOKEN_LESS,
    TOKEN_LESS_EQUAL,
    TOKEN_GREATER,
    TOKEN_GREATER_EQUAL,
    TOKEN_AND,
    TOKEN_OR,
    TOKEN_DOT,
    TOKEN_COMMA,
    TOKEN_LEFT_BRACE,
    TOKEN_RIGHT_BRACE,
    TOKEN_LEFT_BRACKET,
    TOKEN_RIGHT_BRACKET,
    TOKEN_KW_BOOL,
    TOKEN_KW_BREAK,
    TOKEN_KW_CHAR,
    TOKEN_KW_CONTINUE,
    TOKEN_KW_ELSE,
    TOKEN_KW_FALSE,
    TOKEN_KW_FLOAT32,
    TOKEN_KW_FLOAT64,
    TOKEN_KW_FOR,
    TOKEN_KW_IF,
    TOKEN_KW_INT8,
    TOKEN_KW_INT16,
    TOKEN_KW_INT32,
    TOKEN_KW_INT64,
    TOKEN_KW_RETURN,
    TOKEN_KW_STRING,
    TOKEN_KW_TRUE,
    TOKEN_KW_UINT8,
    TOKEN_KW_UINT16,
    TOKEN_KW_UINT32,
    TOKEN_KW_UINT64,
    TOKEN_KW_VAR,
    TOKEN_KW_VOID,
    TOKEN_KW_WHILE,
    TOKEN_RESERVED_CLASS,
    TOKEN_RESERVED_IMPORT
};
/* Includes both active and reserved keywords. */
bool lexer_is_keyword(enum token_type type);

struct token
{
    enum token_type type;
    struct source_span span;
    unsigned char value; /* First spelling byte; zero for EOF. Not a decoded value. */
};

enum lexer_error_kind
{
    LEXER_ERROR_INVALID_BYTE,
    LEXER_ERROR_UNSUPPORTED_CHARACTER,
    LEXER_ERROR_UNTERMINATED_COMMENT,
    LEXER_ERROR_FORBIDDEN_OPERATOR,
    LEXER_ERROR_MALFORMED_NUMBER,
    LEXER_ERROR_UNSUPPORTED_LITERAL, /* Legacy value; no longer emitted. */
    LEXER_ERROR_UNKNOWN_ESCAPE,
    LEXER_ERROR_DANGLING_ESCAPE,
    LEXER_ERROR_LITERAL_CONTROL,
    LEXER_ERROR_UNTERMINATED_LITERAL,
    LEXER_ERROR_CHARACTER_LENGTH
};

struct lexer_diagnostic
{
    enum lexer_error_kind kind;
    struct source_span span;
};

/* Read the current byte without advancing position. */
int lexer_peek(const char *source, size_t length, size_t position);

/* Read the current byte and increment *position only on success.
 * A non-null position must point to a valid writable size_t. */
int lexer_advance(const char *source, size_t length, size_t *position);

/* Read n bytes ahead without advancing; zero n reads the current byte.
 * After validating position < length, check n >= length - position before
 * addition to prevent overflow. */
int lexer_peek_n_ahead(const char *source, size_t length, size_t position, size_t n);

/* Match the expected byte; advance once only on a match.
 * Return 1 on match, 0 on mismatch, EOF at/beyond length, or a negative error.
 * A non-null position must point to a valid writable size_t.
 * Mismatch, EOF and errors leave the offset unchanged. Compare with 1 explicitly;
 * negative statuses are nonzero too. */
int lexer_match(const char *source, size_t length, size_t *position, unsigned char expected);

/* True only for ASCII space (0x20) and 0x09-0x0D; false for all other integers. */
bool lexer_is_whitespace(int character);

/* Skip consecutive ASCII whitespace within length and return the next unsigned
 * byte without consuming it, or EOF. A non-null position must be writable.
 * Null source takes precedence over null position; errors leave state unchanged.
 * An initial offset >= length is unchanged. Consuming trailing whitespace
 * advances to length and returns EOF. Embedded zero is a non-whitespace byte. */
int lexer_skip_whitespace(const char *source, size_t length, size_t *position);

/* Decode the byte following a backslash: return its ASCII value (including
 * zero), or LEXER_LEXICAL_ERROR for any other integer. No state or allocation.
 * Both quoted-literal scanners use this fixed RFC 0002 escape mapping. */
int lexer_decode_escape(int character);

/* Classify the next identifier/keyword, number, quoted literal or operator.
 * Skip whitespace and comments. Raw byte helper contracts remain unchanged.
 * Return 0 for a token, EOF for TOKEN_EOF, or a named negative error.
 * EOF has an empty span at length after trivia; repeated EOF is stable.
 * Check order: null lexer, null source, null token, offset > length.
 * Zero line/column returns INVALID_ARGUMENT; coordinate overflow returns
 * OUT_OF_BOUNDS. Callers resuming mid-source supply consistent coordinates.
 * All failures preserve lexer and token. On LEXICAL_ERROR only,
 * write the optional diagnostic (NULL discards it). Other returns leave it
 * unchanged. Stop on failure: retrying the same cursor repeats the error.
 * Spans retain source identity and inclusive start/exclusive end positions.
 * LF advances line and resets column to 1; other bytes advance column once.
 * Source is borrowed, immutable and length-delimited. Tokens own no storage.
 * Initialize position to {0, 1, 1}. All non-null pointers must be valid, outputs
 * must not alias each other or source, and source must provide length bytes.
 * Internal scanners operate only on validated working copies of lexer state. */
int lexer_next_token(struct lexer *lexer, struct token *token, struct lexer_diagnostic *diagnostic);
/* Prototype validators share tokenization but accept arbitrary non-NUL
 * comment bytes. Structural checks also allow opaque quoted contents.
 * Unsupported input is TOKEN_UNKNOWN, never evidence of valid syntax. */
enum lexer_mode
{
    LEXER_STRICT,
    LEXER_FUNCTION_SUBSET,
    LEXER_DELIMITERS
};

int lexer_next_in_mode(struct lexer *lexer, struct token *token,
                       struct lexer_diagnostic *diagnostic, enum lexer_mode mode);
#endif
