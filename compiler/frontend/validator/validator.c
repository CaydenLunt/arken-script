#include "validator.h"
#include "linked_list.h"

enum
{
    TOKEN_END = 256,
    TOKEN_NAME,
    TOKEN_RETURN,
    TOKEN_VOID,
    TOKEN_ERROR
};

typedef struct Parser
{
    FILE *source;
    int current;
    size_t line, column;
    int token;
    size_t token_line, token_column;
    ValidatorDiagnostic *diagnostic;
} Parser;

static bool fail_at(Parser *parser, size_t line, size_t column, const char *message)
{
    if (parser->diagnostic->message == NULL)
    {
        parser->diagnostic->line = line;
        parser->diagnostic->column = column;
        parser->diagnostic->message = message;
    }
    return false;
}

/* Check the current byte before consuming it. Lookahead may follow an earlier syntax error. */
static bool has_source_byte(Parser *parser)
{
    if (parser->current == '\0')
    {
        return fail_at(parser, parser->line, parser->column, "unexpected NUL byte");
    }
    return parser->current != EOF;
}

static void advance(Parser *parser)
{
    if (parser->current == '\n')
    {
        ++parser->line;
        parser->column = 1;
    }
    else
    {
        ++parser->column;
    }
    parser->current = fgetc(parser->source);
}

static bool name_start(int ch)
{
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_';
}

static bool name_part(int ch)
{
    return name_start(ch) || (ch >= '0' && ch <= '9');
}

static void next_token(Parser *parser)
{
    for (;;)
    {
        while (parser->current == ' ' || parser->current == '\t' || parser->current == '\r' ||
               parser->current == '\n' || parser->current == '\f' || parser->current == '\v')
        {
            advance(parser);
        }
        parser->token_line = parser->line;
        parser->token_column = parser->column;
        if (parser->current != '/')
        {
            break;
        }
        advance(parser);
        if (parser->current == '/')
        {
            while (parser->current != '\n' && has_source_byte(parser))
            {
                advance(parser);
            }
        }
        else if (parser->current == '*')
        {
            bool closed = false;
            advance(parser);
            while (has_source_byte(parser))
            {
                if (parser->current == '*')
                {
                    advance(parser);
                    if (parser->current == '/')
                    {
                        advance(parser);
                        closed = true;
                        break;
                    }
                }
                else
                {
                    advance(parser);
                }
            }
            if (!closed)
            {
                fail_at(parser, parser->token_line, parser->token_column,
                        ferror(parser->source) ? "source read failed"
                                               : "unterminated block comment");
                parser->token = TOKEN_ERROR;
                return;
            }
        }
        else
        {
            fail_at(parser, parser->token_line, parser->token_column,
                    "unexpected '/' in function syntax");
            parser->token = TOKEN_ERROR;
            return;
        }
    }
    if (!has_source_byte(parser))
    {
        parser->token = parser->current == EOF ? TOKEN_END : TOKEN_ERROR;
        if (ferror(parser->source))
        {
            fail_at(parser, parser->line, parser->column, "source read failed");
            parser->token = TOKEN_ERROR;
        }
        return;
    }
    if (name_start(parser->current))
    {
        /* Saturating length avoids a fixed identifier length limit. */
        char word[7] = {0};
        size_t length = 0;
        do
        {
            if (length < sizeof word)
            {
                word[length++] = (char)parser->current;
            }
            advance(parser);
        } while (name_part(parser->current));
        parser->token = TOKEN_NAME;
        if (length == 6 && word[0] == 'r' && word[1] == 'e' && word[2] == 't' && word[3] == 'u' &&
            word[4] == 'r' && word[5] == 'n')
        {
            parser->token = TOKEN_RETURN;
        }
        else if (length == 4 && word[0] == 'v' && word[1] == 'o' && word[2] == 'i' &&
                 word[3] == 'd')
        {
            parser->token = TOKEN_VOID;
        }
        return;
    }
    parser->token = parser->current;
    advance(parser);
}

static bool expect(Parser *parser, int token, const char *message)
{
    if (parser->token != token)
    {
        return fail_at(parser, parser->token_line, parser->token_column, message);
    }
    next_token(parser);
    return true;
}

static bool function(Parser *parser)
{
    if (parser->token != TOKEN_NAME && parser->token != TOKEN_VOID)
    {
        return fail_at(parser, parser->token_line, parser->token_column,
                       "expected function return type");
    }
    next_token(parser);
    if (!expect(parser, TOKEN_NAME, "expected function name") ||
        !expect(parser, '(', "expected '(' after function name"))
    {
        return false;
    }
    if (parser->token != ')')
    {
        for (;;)
        {
            if (!expect(parser, TOKEN_NAME, "expected parameter type") ||
                !expect(parser, TOKEN_NAME, "expected parameter name"))
            {
                return false;
            }
            if (parser->token != ',')
            {
                break;
            }
            next_token(parser);
        }
    }
    if (!expect(parser, ')', "expected ')' after parameters") ||
        !expect(parser, '{', "expected '{' before function body"))
    {
        return false;
    }
    while (parser->token == TOKEN_RETURN)
    {
        next_token(parser);
        if (!expect(parser, ';', "expected ';' after return"))
        {
            return false;
        }
    }
    return expect(parser, '}', "expected '}' or a 'return;' statement");
}

bool validator_validate(FILE *source, ValidatorDiagnostic *diagnostic)
{
    Parser parser = {0};
    if (diagnostic == NULL)
    {
        return false;
    }
    diagnostic->line = 0;
    diagnostic->column = 0;
    diagnostic->message = NULL;
    parser.diagnostic = diagnostic;
    if (source == NULL)
    {
        return fail_at(&parser, 1, 1, "source stream is NULL");
    }
    parser.source = source;
    parser.line = 1;
    parser.column = 1;
    parser.current = fgetc(source);
    next_token(&parser);
    while (parser.token != TOKEN_END)
    {
        if (!function(&parser))
        {
            return false;
        }
    }
    return diagnostic->message == NULL;
}

bool validator_validate_delimiters(FILE *source, ValidatorDiagnostic *diagnostic)
{
    Parser parser = {0};
    DelimiterNode *stack = NULL;
    if (diagnostic == NULL)
    {
        return false;
    }
    diagnostic->line = 0;
    diagnostic->column = 0;
    diagnostic->message = NULL;
    parser.diagnostic = diagnostic;
    if (source == NULL)
    {
        return fail_at(&parser, 1, 1, "source stream is NULL");
    }
    parser.source = source;
    parser.line = 1;
    parser.column = 1;
    parser.current = fgetc(source);
    while (has_source_byte(&parser) && diagnostic->message == NULL)
    {
        int ch = parser.current;
        size_t line = parser.line, column = parser.column;
        advance(&parser);
        if (ch == '/')
        {
            if (parser.current == '/')
            {
                while (has_source_byte(&parser) && parser.current != '\n')
                {
                    advance(&parser);
                }
            }
            else if (parser.current == '*')
            {
                bool closed = false;
                advance(&parser);
                while (has_source_byte(&parser))
                {
                    int previous = parser.current;
                    advance(&parser);
                    if (previous == '*' && parser.current == '/')
                    {
                        advance(&parser);
                        closed = true;
                        break;
                    }
                }
                if (!closed)
                {
                    fail_at(&parser, line, column, "unterminated block comment");
                }
            }
        }
        else if (ch == '\'' || ch == '"')
        {
            bool closed = false;
            while (has_source_byte(&parser) && parser.current != '\n' && parser.current != '\r')
            {
                int literal = parser.current;
                advance(&parser);
                if (literal == ch)
                {
                    closed = true;
                    break;
                }
                if (literal == '\\')
                {
                    if (!has_source_byte(&parser) || parser.current == '\n' ||
                        parser.current == '\r')
                    {
                        break;
                    }
                    advance(&parser);
                }
            }
            if (!closed)
            {
                fail_at(&parser, line, column, "unterminated quoted literal");
            }
        }
        else if (ch == '(' || ch == '[' || ch == '{')
        {
            if (!linked_list_push(&stack, (char)ch, line, column))
            {
                fail_at(&parser, line, column, "out of memory tracking delimiters");
            }
        }
        else if (ch == ')' || ch == ']' || ch == '}')
        {
            char expected = ch == ')' ? '(' : ch == ']' ? '[' : '{';
            const DelimiterNode *opening = linked_list_peek(stack);
            if (opening == NULL)
            {
                fail_at(&parser, line, column, "unexpected closing delimiter");
            }
            else if (opening->delimiter != expected)
            {
                fail_at(&parser, line, column, "mismatched closing delimiter");
            }
            else
            {
                linked_list_pop(&stack);
            }
        }
    }
    if (ferror(source))
    {
        fail_at(&parser, parser.line, parser.column, "source read failed");
    }
    if (stack != NULL)
    {
        fail_at(&parser, stack->line, stack->column, "unclosed delimiter");
    }
    linked_list_clear(&stack);
    return diagnostic->message == NULL;
}
