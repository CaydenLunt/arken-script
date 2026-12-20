#include "validator.h"
#include "linked_list.h"
#include "../lexer/lexer.h"
#include <stdlib.h>

typedef struct Parser
{
    struct lexer lexer;
    struct token token;
    enum lexer_mode mode;
    ValidatorDiagnostic *diagnostic;
} Parser;

static bool fail_at(Parser *parser, ValidatorDiagnosticCode code, size_t line, size_t column,
                    const char *message)
{
    if (parser->diagnostic->code == VALIDATOR_DIAG_NONE)
    {
        parser->diagnostic->code = code;
        parser->diagnostic->line = line;
        parser->diagnostic->column = column;
        parser->diagnostic->message = message;
    }
    return false;
}

static void next_token(Parser *parser)
{
    struct lexer_diagnostic error;
    int status = lexer_next_in_mode(&parser->lexer, &parser->token, &error, parser->mode);
    if (status == 0 && parser->mode == LEXER_FUNCTION_SUBSET && parser->token.type == TOKEN_SLASH)
    {
        struct source_position slash = parser->token.span.start;
        fail_at(parser, VALIDATOR_DIAG_SYNTAX, slash.line, slash.column,
                "unexpected '/' in function syntax");
        return;
    }
    if (status == 0 || status == EOF)
        return;

    struct source_position at = parser->lexer.position;
    ValidatorDiagnosticCode code = VALIDATOR_DIAG_POSITION_OVERFLOW;
    const char *message = "source position overflow";
    if (status == LEXER_LEXICAL_ERROR)
    {
        code = VALIDATOR_DIAG_LEXICAL;
        at = error.span.start;
        switch (error.kind)
        {
        case LEXER_ERROR_INVALID_BYTE:
            message = "unexpected NUL byte";
            break;
        case LEXER_ERROR_UNTERMINATED_COMMENT:
            message = "unterminated block comment";
            break;
        case LEXER_ERROR_UNTERMINATED_LITERAL:
            message = "unterminated quoted literal";
            break;
        default:
            message = "invalid token";
        }
    }
    fail_at(parser, code, at.line, at.column, message);
    parser->token.type = TOKEN_UNKNOWN;
    parser->token.span.start = at;
}

/* The prototype reserves only void and return among the lexer keywords. */
static bool is_name(enum token_type type)
{
    return type == TOKEN_IDENTIFIER ||
           (lexer_is_keyword(type) && type != TOKEN_KW_VOID && type != TOKEN_KW_RETURN);
}

static bool expect(Parser *parser, enum token_type token, const char *message)
{
    if (parser->token.type != token && !(token == TOKEN_IDENTIFIER && is_name(parser->token.type)))
    {
        return fail_at(parser, VALIDATOR_DIAG_SYNTAX, parser->token.span.start.line,
                       parser->token.span.start.column, message);
    }
    next_token(parser);
    return true;
}

static bool function(Parser *parser)
{
    if (!is_name(parser->token.type) && parser->token.type != TOKEN_KW_VOID)
    {
        return fail_at(parser, VALIDATOR_DIAG_SYNTAX, parser->token.span.start.line,
                       parser->token.span.start.column, "expected function return type");
    }
    next_token(parser);
    if (!expect(parser, TOKEN_IDENTIFIER, "expected function name") ||
        !expect(parser, TOKEN_LEFT_PAREN, "expected '(' after function name"))
    {
        return false;
    }
    if (parser->token.type != TOKEN_RIGHT_PAREN)
    {
        for (;;)
        {
            if (!expect(parser, TOKEN_IDENTIFIER, "expected parameter type") ||
                !expect(parser, TOKEN_IDENTIFIER, "expected parameter name"))
            {
                return false;
            }
            if (parser->token.type != TOKEN_COMMA)
            {
                break;
            }
            next_token(parser);
        }
    }
    if (!expect(parser, TOKEN_RIGHT_PAREN, "expected ')' after parameters") ||
        !expect(parser, TOKEN_LEFT_BRACE, "expected '{' before function body"))
    {
        return false;
    }
    while (parser->token.type == TOKEN_KW_RETURN)
    {
        next_token(parser);
        if (!expect(parser, TOKEN_SEMICOLON, "expected ';' after return"))
        {
            return false;
        }
    }
    return expect(parser, TOKEN_RIGHT_BRACE, "expected '}' or a 'return;' statement");
}

static void check_functions(Parser *parser)
{
    next_token(parser);
    while (parser->diagnostic->code == VALIDATOR_DIAG_NONE && parser->token.type != TOKEN_EOF)
    {
        if (!function(parser))
            break;
    }
}

int validator_format_diagnostic(const ValidatorDiagnostic *diagnostic, char *buffer,
                                size_t capacity)
{
    if (!diagnostic || !diagnostic->message || (!buffer && capacity))
        return -1;
    if (diagnostic->actual_closer && diagnostic->expected_closer)
        return snprintf(buffer, capacity, "%s: got '%c', expected '%c' for opener at %zu:%zu",
                        diagnostic->message, diagnostic->actual_closer, diagnostic->expected_closer,
                        diagnostic->opening_line, diagnostic->opening_column);
    if (diagnostic->actual_closer)
        return snprintf(buffer, capacity, "%s '%c'", diagnostic->message,
                        diagnostic->actual_closer);
    if (diagnostic->expected_closer)
        return snprintf(buffer, capacity, "%s: expected '%c' for opener at %zu:%zu",
                        diagnostic->message, diagnostic->expected_closer, diagnostic->opening_line,
                        diagnostic->opening_column);
    return snprintf(buffer, capacity, "%s", diagnostic->message);
}

static char closing_delimiter(char opener)
{
    return opener == '(' ? ')' : opener == '[' ? ']' : '}';
}

static void record_opening(ValidatorDiagnostic *diagnostic, const DelimiterNode *opening)
{
    diagnostic->expected_closer = closing_delimiter(opening->delimiter);
    diagnostic->opening_line = opening->line;
    diagnostic->opening_column = opening->column;
}

static void check_delimiters(Parser *parser)
{
    DelimiterNode *stack = NULL;
    while (parser->diagnostic->code == VALIDATOR_DIAG_NONE)
    {
        next_token(parser);
        if (parser->diagnostic->code != VALIDATOR_DIAG_NONE || parser->token.type == TOKEN_EOF)
            break;
        int ch = parser->token.value;
        size_t line = parser->token.span.start.line;
        size_t column = parser->token.span.start.column;
        if (ch == '(' || ch == '[' || ch == '{')
        {
            if (!linked_list_push(&stack, (char)ch, line, column))
            {
                fail_at(parser, VALIDATOR_DIAG_ALLOCATION, line, column,
                        "out of memory tracking delimiters");
            }
        }
        else if (ch == ')' || ch == ']' || ch == '}')
        {
            const DelimiterNode *opening = linked_list_peek(stack);
            if (opening == NULL)
            {
                fail_at(parser, VALIDATOR_DIAG_DELIMITER, line, column,
                        "unexpected closing delimiter");
                parser->diagnostic->actual_closer = (char)ch;
            }
            else if (closing_delimiter(opening->delimiter) != ch)
            {
                fail_at(parser, VALIDATOR_DIAG_DELIMITER, line, column,
                        "mismatched closing delimiter");
                parser->diagnostic->actual_closer = (char)ch;
                record_opening(parser->diagnostic, opening);
            }
            else
            {
                linked_list_pop(&stack);
            }
        }
    }
    if (stack != NULL && parser->diagnostic->code == VALIDATOR_DIAG_NONE)
    {
        record_opening(parser->diagnostic, stack);
        fail_at(parser, VALIDATOR_DIAG_DELIMITER, stack->line, stack->column, "unclosed delimiter");
    }
    linked_list_clear(&stack);
}

static bool validate(FILE *source, ValidatorDiagnostic *diagnostic, enum lexer_mode mode)
{
    Parser parser = {0};
    char *bytes = NULL;
    size_t capacity = 0, length = 0;
    if (!diagnostic)
        return false;
    *diagnostic = (ValidatorDiagnostic){0};
    parser.diagnostic = diagnostic;
    parser.mode = mode;
    if (!source)
        return fail_at(&parser, VALIDATOR_DIAG_IO, 1, 1, "source stream is NULL");

    /* Read from the current position, including non-seekable streams. */
    while (!ferror(source))
    {
        if (length == capacity)
        {
            /* Probe before growing, including the initial empty buffer. */
            int byte = fgetc(source);
            if (byte == EOF)
                break;
            size_t growth = capacity ? capacity : 4096;
            char *expanded =
                growth > SIZE_MAX - capacity ? NULL : realloc(bytes, capacity + growth);
            if (!expanded)
            {
                free(bytes);
                return fail_at(&parser, VALIDATOR_DIAG_ALLOCATION, 1, 1,
                               "out of memory reading source");
            }
            bytes = expanded;
            capacity += growth;
            bytes[length++] = (char)byte;
        }
        size_t count = fread(bytes + length, 1, capacity - length, source);
        length += count;
        if (ferror(source) || count == 0)
            break;
    }
    if (ferror(source))
    {
        /* Only failed reads need a second pass to locate the first missing byte. */
        size_t line = 1, column = 1;
        for (size_t i = 0; i < length; ++i)
        {
            if (bytes[i] == '\n')
            {
                ++line;
                column = 1;
            }
            else
                ++column;
        }
        free(bytes);
        return fail_at(&parser, VALIDATOR_DIAG_IO, line, column, "source read failed");
    }
    parser.lexer = (struct lexer){bytes ? bytes : "", length, 0, {0, 1, 1}};
    if (mode == LEXER_DELIMITERS)
        check_delimiters(&parser);
    else
        check_functions(&parser);

    free(bytes);
    return diagnostic->code == VALIDATOR_DIAG_NONE;
}

bool validator_validate(FILE *source, ValidatorDiagnostic *diagnostic)
{
    return validate(source, diagnostic, LEXER_FUNCTION_SUBSET);
}

bool validator_validate_delimiters(FILE *source, ValidatorDiagnostic *diagnostic)
{
    return validate(source, diagnostic, LEXER_DELIMITERS);
}
