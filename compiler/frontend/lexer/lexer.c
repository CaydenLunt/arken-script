#include "lexer.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

_Static_assert(CHAR_BIT == 8, "Arken lexer requires 8-bit bytes");
_Static_assert(EOF != LEXER_INVALID_SOURCE && EOF != LEXER_OUT_OF_BOUNDS &&
                   EOF != LEXER_INVALID_ARGUMENT && EOF != LEXER_LEXICAL_ERROR &&
                   EOF != LEXER_UNSUPPORTED,
               "Arken lexer requires EOF distinct from all lexer statuses");

/* Validate pointer arguments in source-first order without dereferencing them. */
static inline int lexer_validate_arguments(const char *source, const size_t *position)
{
    if (source == NULL)
        return LEXER_INVALID_SOURCE;
    if (position == NULL)
        return LEXER_INVALID_ARGUMENT;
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
    return character == 0x20 || (character >= 0x09 && character <= 0x0D);
}

int lexer_skip_whitespace(const char *source, size_t length, size_t *position)
{
    int result = lexer_validate_arguments(source, position);
    if (result < 0)
    {
        return result;
    }

    size_t cursor = *position;

    while (cursor < length && lexer_is_whitespace((unsigned char)source[cursor]))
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
    int result = lexer_peek(lexer->source, lexer->length, lexer->position.offset);
    if (result < 0)
    {
        return result;
    }
    if ((result == '\n' && lexer->position.line == (size_t)-1) ||
        (result != '\n' && lexer->position.column == (size_t)-1))
    {
        return LEXER_OUT_OF_BOUNDS;
    }
    result = lexer_advance(lexer->source, lexer->length, &lexer->position.offset);
    if (result < 0)
    {
        return result;
    }
    if (result == '\n')
    {
        ++lexer->position.line;
        lexer->position.column = 1;
    }
    else
    {
        ++lexer->position.column;
    }
    return result;
}

/* The scanners below are private: next_token validates arguments and supplies
 * a working copy. Only it commits cursor/token state after successful scanning. */
static bool lexer_is_valid_source_byte(int character)
{
    return (character >= 0x20 && character <= 0x7E) || lexer_is_whitespace(character);
}

static int lexer_report_error(struct lexer_diagnostic *diagnostic, enum lexer_error_kind kind,
                              uint32_t source_id, struct source_position start,
                              struct source_position end)
{
    if (diagnostic != NULL)
    {
        diagnostic->kind = kind;
        diagnostic->span = (struct source_span){source_id, start, end};
    }
    return kind == LEXER_ERROR_UNSUPPORTED_LITERAL ? LEXER_UNSUPPORTED : LEXER_LEXICAL_ERROR;
}

static int lexer_current(const struct lexer *lexer)
{
    return lexer_peek(lexer->source, lexer->length, lexer->position.offset);
}

static int lexer_following(const struct lexer *lexer)
{
    return lexer_peek_n_ahead(lexer->source, lexer->length, lexer->position.offset, 1);
}

/* The offending byte is known to exist. Advance on the working copy to obtain
 * its endpoint, preserving overflow behavior rather than wrapping coordinates. */
static int lexer_byte_error(struct lexer *lexer, struct lexer_diagnostic *diagnostic,
                            enum lexer_error_kind kind)
{
    struct source_position start = lexer->position;
    int result = lexer_advance_state(lexer);
    if (result < 0)
        return result;
    return lexer_report_error(diagnostic, kind, lexer->source_id, start, lexer->position);
}

/* Consume at most one comment: 1 consumed, 0 no opener, negative on error.
 * Leave the LF terminating a line comment for the whitespace path. */
static int lexer_skip_comments(struct lexer *lexer, struct lexer_diagnostic *diagnostic,
                               bool strict)
{
    int following;
    int result;
    struct source_position start = lexer->position;
    if (lexer_current(lexer) != '/')
        return 0;
    following = lexer_following(lexer);
    if (following != '/' && following != '*')
        return 0;
    result = lexer_advance_state(lexer);
    if (result < 0)
        return result;
    result = lexer_advance_state(lexer);
    if (result < 0)
        return result;
    for (;;)
    {
        int character = lexer_current(lexer);
        if (character == EOF)
        {
            if (following == '/')
                return 1;
            return lexer_report_error(diagnostic, LEXER_ERROR_UNTERMINATED_COMMENT,
                                      lexer->source_id, start, lexer->position);
        }
        if (character == 0 || (strict && !lexer_is_valid_source_byte(character)))
            return lexer_byte_error(lexer, diagnostic, LEXER_ERROR_INVALID_BYTE);
        if (following == '/' && character == '\n')
            return 1;
        if (following == '*' && character == '*' && lexer_following(lexer) == '/')
        {
            result = lexer_advance_state(lexer);
            if (result < 0)
                return result;
            result = lexer_advance_state(lexer);
            return result < 0 ? result : 1;
        }
        result = lexer_advance_state(lexer);
        if (result < 0)
            return result;
    }
}

static int lexer_skip_trivia(struct lexer *lexer, struct lexer_diagnostic *diagnostic, bool strict)
{
    for (;;)
    {
        int result;
        while (lexer_is_whitespace(lexer_current(lexer)))
        {
            result = lexer_advance_state(lexer);
            if (result < 0)
                return result;
        }
        result = lexer_skip_comments(lexer, diagnostic, strict);
        if (result < 0)
            return result;
        if (result == 0)
            return 0;
    }
}

static bool lexer_is_identifier_start(int character)
{
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z') ||
           character == '_';
}

static bool lexer_is_digit(int character)
{
    return character >= '0' && character <= '9';
}

static bool lexer_is_identifier_continue(int character)
{
    return lexer_is_identifier_start(character) || lexer_is_digit(character);
}

static const struct
{
    const char *spelling;
    enum token_type type;
} keywords[] = {{"bool", TOKEN_KW_BOOL},         {"break", TOKEN_KW_BREAK},
                {"char", TOKEN_KW_CHAR},         {"continue", TOKEN_KW_CONTINUE},
                {"else", TOKEN_KW_ELSE},         {"false", TOKEN_KW_FALSE},
                {"float32", TOKEN_KW_FLOAT32},   {"float64", TOKEN_KW_FLOAT64},
                {"for", TOKEN_KW_FOR},           {"if", TOKEN_KW_IF},
                {"int8", TOKEN_KW_INT8},         {"int16", TOKEN_KW_INT16},
                {"int32", TOKEN_KW_INT32},       {"int64", TOKEN_KW_INT64},
                {"return", TOKEN_KW_RETURN},     {"string", TOKEN_KW_STRING},
                {"true", TOKEN_KW_TRUE},         {"uint8", TOKEN_KW_UINT8},
                {"uint16", TOKEN_KW_UINT16},     {"uint32", TOKEN_KW_UINT32},
                {"uint64", TOKEN_KW_UINT64},     {"var", TOKEN_KW_VAR},
                {"void", TOKEN_KW_VOID},         {"while", TOKEN_KW_WHILE},
                {"class", TOKEN_RESERVED_CLASS}, {"import", TOKEN_RESERVED_IMPORT}};

bool lexer_is_keyword(enum token_type type)
{
    for (size_t i = 0; i < sizeof keywords / sizeof keywords[0]; ++i)
        if (keywords[i].type == type)
            return true;
    return false;
}

static enum token_type lexer_classify_keyword(const char *spelling, size_t length)
{
    size_t index;
    for (index = 0; index < sizeof keywords / sizeof keywords[0]; ++index)
    {
        if (length == strlen(keywords[index].spelling) &&
            memcmp(spelling, keywords[index].spelling, length) == 0)
            return keywords[index].type;
    }
    return TOKEN_IDENTIFIER;
}

static int lexer_scan_identifier(struct lexer *lexer, struct token *token)
{
    size_t start = lexer->position.offset;
    do
    {
        int result = lexer_advance_state(lexer);
        if (result < 0)
            return result;
    } while (lexer_is_identifier_continue(lexer_current(lexer)));
    token->type = lexer_classify_keyword(lexer->source + start, lexer->position.offset - start);
    return 0;
}

static int lexer_consume_digits(struct lexer *lexer)
{
    while (lexer_is_digit(lexer_current(lexer)))
    {
        int result = lexer_advance_state(lexer);
        if (result < 0)
            return result;
    }
    return 0;
}

static int lexer_scan_number(struct lexer *lexer, struct token *token,
                             struct lexer_diagnostic *diagnostic)
{
    struct source_position start = lexer->position;
    bool malformed = false;
    int result = lexer_consume_digits(lexer);
    if (result < 0)
        return result;
    token->type = TOKEN_INTEGER;
    if (lexer_current(lexer) == '.' && lexer_is_digit(lexer_following(lexer)))
    {
        token->type = TOKEN_FLOAT;
        result = lexer_advance_state(lexer);
        if (result < 0)
            return result;
        result = lexer_consume_digits(lexer);
        if (result < 0)
            return result;
    }
    if (lexer_current(lexer) == 'e' || lexer_current(lexer) == 'E')
    {
        token->type = TOKEN_FLOAT;
        result = lexer_advance_state(lexer);
        if (result < 0)
            return result;
        if (lexer_current(lexer) == '+' || lexer_current(lexer) == '-')
        {
            result = lexer_advance_state(lexer);
            if (result < 0)
                return result;
        }
        malformed = !lexer_is_digit(lexer_current(lexer));
        if (malformed && lexer_current(lexer) != EOF &&
            !lexer_is_valid_source_byte(lexer_current(lexer)))
            return lexer_byte_error(lexer, diagnostic, LEXER_ERROR_INVALID_BYTE);
        result = lexer_consume_digits(lexer);
        if (result < 0)
            return result;
    }
    if (lexer_is_identifier_start(lexer_current(lexer)))
    {
        malformed = true;
        do
        {
            result = lexer_advance_state(lexer);
            if (result < 0)
                return result;
        } while (lexer_is_identifier_continue(lexer_current(lexer)));
    }
    if (malformed)
    {
        return lexer_report_error(diagnostic, LEXER_ERROR_MALFORMED_NUMBER, lexer->source_id, start,
                                  lexer->position);
    }
    return 0;
}

int lexer_decode_escape(int character)
{
    switch (character)
    {
    case '\\':
        return '\\';
    case '"':
        return '"';
    case '\'':
        return '\'';
    case 'n':
        return '\n';
    case 'r':
        return '\r';
    case 't':
        return '\t';
    case '0':
        return 0;
    default:
        return LEXER_LEXICAL_ERROR;
    }
}

/* Matching delimiters differ, but content and error precedence are shared.
 * Saturate the decoded count at two: only character cardinality needs it.
 * Tokens retain source spelling; decoded bytes never become lexer input. */
static int lexer_scan_literal(struct lexer *lexer, struct token *token,
                              struct lexer_diagnostic *diagnostic, bool strict)
{
    struct source_position start = lexer->position;
    int quote = lexer_current(lexer);
    unsigned int count = 0;
    int result = lexer_advance_state(lexer);
    if (result < 0)
        return result;
    for (;;)
    {
        int character = lexer_current(lexer);
        if (character == EOF || character == '\r' || character == '\n')
            return lexer_report_error(diagnostic, LEXER_ERROR_UNTERMINATED_LITERAL,
                                      lexer->source_id, start, lexer->position);
        if (character == 0 || (strict && !lexer_is_valid_source_byte(character)))
            return lexer_byte_error(lexer, diagnostic, LEXER_ERROR_INVALID_BYTE);
        if (strict && character < 0x20)
            return lexer_byte_error(lexer, diagnostic, LEXER_ERROR_LITERAL_CONTROL);
        if (character == quote)
        {
            result = lexer_advance_state(lexer);
            if (result < 0)
                return result;
            if (strict && quote == '\'' && count != 1)
                return lexer_report_error(diagnostic, LEXER_ERROR_CHARACTER_LENGTH,
                                          lexer->source_id, start, lexer->position);
            token->type = quote == '"' ? TOKEN_STRING : TOKEN_CHARACTER;
            return 0;
        }
        if (character == '\\')
        {
            struct source_position escape = lexer->position;
            result = lexer_advance_state(lexer);
            if (result < 0)
                return result;
            character = lexer_current(lexer);
            if (!strict && (character == EOF || character == '\r' || character == '\n'))
                return lexer_report_error(diagnostic, LEXER_ERROR_UNTERMINATED_LITERAL,
                                          lexer->source_id, start, lexer->position);
            if (character == EOF)
                return lexer_report_error(diagnostic, LEXER_ERROR_DANGLING_ESCAPE, lexer->source_id,
                                          escape, lexer->position);
            if (character == 0 || (strict && !lexer_is_valid_source_byte(character)))
                return lexer_byte_error(lexer, diagnostic, LEXER_ERROR_INVALID_BYTE);
            if (strict && character < 0x20)
                return lexer_byte_error(lexer, diagnostic, LEXER_ERROR_LITERAL_CONTROL);
            result = lexer_advance_state(lexer);
            if (result < 0)
                return result;
            if (strict && lexer_decode_escape(character) < 0)
                return lexer_report_error(diagnostic, LEXER_ERROR_UNKNOWN_ESCAPE, lexer->source_id,
                                          escape, lexer->position);
        }
        else
        {
            result = lexer_advance_state(lexer);
            if (result < 0)
                return result;
        }
        if (count < 2)
            ++count;
    }
}

static int lexer_scan_operator_or_punctuation(struct lexer *lexer, struct token *token,
                                              struct lexer_diagnostic *diagnostic)
{
    int character = lexer_current(lexer);
    int following = lexer_following(lexer);
    int result;
    bool pair = false;
    if ((character == '+' || character == '-') && following == character)
    {
        struct source_position start = lexer->position;
        result = lexer_advance_state(lexer);
        if (result < 0)
            return result;
        result = lexer_advance_state(lexer);
        if (result < 0)
            return result;
        return lexer_report_error(diagnostic, LEXER_ERROR_FORBIDDEN_OPERATOR, lexer->source_id,
                                  start, lexer->position);
    }
    switch (character)
    {
    case '+':
        token->type = TOKEN_PLUS;
        break;
    case '-':
        token->type = TOKEN_MINUS;
        break;
    case '*':
        token->type = TOKEN_STAR;
        break;
    case '/':
        token->type = TOKEN_SLASH;
        break;
    case '%':
        token->type = TOKEN_PERCENT;
        break;
    case '!':
        pair = following == '=';
        token->type = pair ? TOKEN_NOT_EQUAL : TOKEN_NOT;
        break;
    case '=':
        pair = following == '=';
        token->type = pair ? TOKEN_EQUAL : TOKEN_ASSIGN;
        break;
    case '<':
        pair = following == '=';
        token->type = pair ? TOKEN_LESS_EQUAL : TOKEN_LESS;
        break;
    case '>':
        pair = following == '=';
        token->type = pair ? TOKEN_GREATER_EQUAL : TOKEN_GREATER;
        break;
    case '&':
        pair = following == '&';
        token->type = TOKEN_AND;
        break;
    case '|':
        pair = following == '|';
        token->type = TOKEN_OR;
        break;
    case '.':
        token->type = TOKEN_DOT;
        break;
    case ',':
        token->type = TOKEN_COMMA;
        break;
    case ';':
        token->type = TOKEN_SEMICOLON;
        break;
    case '(':
        token->type = TOKEN_LEFT_PAREN;
        break;
    case ')':
        token->type = TOKEN_RIGHT_PAREN;
        break;
    case '{':
        token->type = TOKEN_LEFT_BRACE;
        break;
    case '}':
        token->type = TOKEN_RIGHT_BRACE;
        break;
    case '[':
        token->type = TOKEN_LEFT_BRACKET;
        break;
    case ']':
        token->type = TOKEN_RIGHT_BRACKET;
        break;
    default:
        return lexer_byte_error(lexer, diagnostic, LEXER_ERROR_UNSUPPORTED_CHARACTER);
    }
    if ((character == '&' || character == '|') && !pair)
        return lexer_byte_error(lexer, diagnostic, LEXER_ERROR_UNSUPPORTED_CHARACTER);
    result = lexer_advance_state(lexer);
    if (result < 0)
        return result;
    if (pair)
    {
        result = lexer_advance_state(lexer);
        if (result < 0)
            return result;
    }
    return 0;
}

int lexer_next_token(struct lexer *lexer, struct token *token, struct lexer_diagnostic *diagnostic)
{
    return lexer_next_in_mode(lexer, token, diagnostic, LEXER_STRICT);
}

int lexer_next_in_mode(struct lexer *lexer, struct token *token,
                       struct lexer_diagnostic *diagnostic, enum lexer_mode mode)
{
    bool strict = mode == LEXER_STRICT;
    struct lexer next;
    struct token output;
    int character;
    int result;
    if (lexer == NULL || mode < LEXER_STRICT || mode > LEXER_DELIMITERS)
        return LEXER_INVALID_ARGUMENT;
    if (lexer->source == NULL)
        return LEXER_INVALID_SOURCE;
    if (token == NULL)
        return LEXER_INVALID_ARGUMENT;
    if (lexer->position.offset > lexer->length)
        return LEXER_OUT_OF_BOUNDS;
    if (lexer->position.line == 0 || lexer->position.column == 0)
        return LEXER_INVALID_ARGUMENT;

    next = *lexer;
    result = lexer_skip_trivia(&next, diagnostic, strict);
    if (result < 0)
        return result;
    character = lexer_current(&next);
    if (character == 0 || (strict && character != EOF && !lexer_is_valid_source_byte(character)))
        return lexer_byte_error(&next, diagnostic, LEXER_ERROR_INVALID_BYTE);
    output.span.source_id = next.source_id;
    output.span.start = next.position;
    output.value = character == EOF ? 0 : (unsigned char)character;
    if (character == EOF)
    {
        output.type = TOKEN_EOF;
        result = 0;
    }
    else if (lexer_is_identifier_start(character))
        result = lexer_scan_identifier(&next, &output);
    else if (strict && lexer_is_digit(character))
        result = lexer_scan_number(&next, &output, diagnostic);
    else if (mode != LEXER_FUNCTION_SUBSET && (character == '"' || character == '\''))
        result = lexer_scan_literal(&next, &output, diagnostic, strict);
    else
    {
        result = lexer_scan_operator_or_punctuation(&next, &output, strict ? diagnostic : NULL);
        if (!strict && result == LEXER_LEXICAL_ERROR)
        {
            next.position = output.span.start;
            output.type = TOKEN_UNKNOWN;
            result = lexer_advance_state(&next);
        }
    }
    if (result < 0)
        return result;
    output.span.end = next.position;
    *lexer = next;
    *token = output;
    return character == EOF ? EOF : 0;
}
