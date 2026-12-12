#include "../../compiler/frontend/lexer/lexer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define MAX_POSITION ((size_t) - 1)
static const unsigned char bytes[] = {'a', 0, 0xFF};

typedef struct
{
    unsigned char byte;
    int result;
    size_t position;
} Step;

typedef struct
{
    const char *name;
    const char *source;
    size_t length, position, distance;
    int null_position;
    size_t step_count;
    Step steps[5];
} Case;

/* Explicit expected results and offsets; sequences retain state between steps. */
static const Case peek_cases[] = {
    {"valid_position", "Hello, World!", 13, 7, 0, 0, 1, {{0, 'W', 7}}},
    {"last_byte", "Hello, World!", 13, 12, 0, 0, 1, {{0, '!', 12}}},
    {"end_of_source", "abc", 3, 3, 0, 0, 1, {{0, EOF, 3}}},
    {"out_of_bounds", "abc", 3, MAX_POSITION, 0, 0, 1, {{0, EOF, MAX_POSITION}}},
    {"empty_source", "", 0, 0, 0, 0, 1, {{0, EOF, 0}}},
    {"null_source", NULL, 1, 0, 0, 0, 1, {{0, LEXER_INVALID_SOURCE, 0}}},
    {"null_before_eof", NULL, 0, 0, 0, 0, 1, {{0, LEXER_INVALID_SOURCE, 0}}},
    {"embedded_zero", (const char *)bytes, sizeof bytes, 1, 0, 0, 1, {{0, 0, 1}}},
    {"unsigned_byte", (const char *)bytes, sizeof bytes, 2, 0, 0, 1, {{0, 255, 2}}},
};

static const Case advance_cases[] = {
    {"valid_position", "abc", 3, 0, 0, 0, 1, {{'a', 'a', 1}}},
    {"last_byte", "abc", 3, 2, 0, 0, 1, {{'c', 'c', 3}}},
    {"end_of_source", "abc", 3, 3, 0, 0, 1, {{0, EOF, 3}}},
    {"out_of_bounds", "abc", 3, 4, 0, 0, 1, {{0, EOF, 4}}},
    {"maximum_position", "abc", 3, MAX_POSITION, 0, 0, 1, {{0, EOF, MAX_POSITION}}},
    {"empty_source", "", 0, 0, 0, 0, 1, {{0, EOF, 0}}},
    {"null_source", NULL, 1, 0, 0, 0, 1, {{0, LEXER_INVALID_SOURCE, 0}}},
    {"null_position", "abc", 3, 0, 0, 1, 1, {{0, LEXER_INVALID_ARGUMENT, 0}}},
    {"null_before_argument", NULL, 0, 0, 0, 1, 1, {{0, LEXER_INVALID_SOURCE, 0}}},
    {"argument_before_eof", "", 0, 0, 0, 1, 1, {{0, LEXER_INVALID_ARGUMENT, 0}}},
    {"null_before_eof", NULL, 0, 0, 0, 0, 1, {{0, LEXER_INVALID_SOURCE, 0}}},
    {"embedded_zero", (const char *)bytes, sizeof bytes, 1, 0, 0, 1, {{0, 0, 2}}},
    {"unsigned_byte", (const char *)bytes, sizeof bytes, 2, 0, 0, 1, {{0xFF, 255, 3}}},
    {"multiple",
     "abc",
     3,
     0,
     0,
     0,
     5,
     {{0, 'a', 1}, {0, 'b', 2}, {0, 'c', 3}, {0, EOF, 3}, {0, EOF, 3}}},
};

static const Case match_cases[] = {
    {"valid_position", "abc", 3, 0, 0, 0, 1, {{'a', 1, 1}}},
    {"last_byte", "abc", 3, 2, 0, 0, 1, {{'c', 1, 3}}},
    {"end_of_source", "abc", 3, 3, 0, 0, 1, {{0, EOF, 3}}},
    {"out_of_bounds", "abc", 3, 4, 0, 0, 1, {{0, EOF, 4}}},
    {"maximum_position", "abc", 3, MAX_POSITION, 0, 0, 1, {{0, EOF, MAX_POSITION}}},
    {"empty_source", "", 0, 0, 0, 0, 1, {{0, EOF, 0}}},
    {"null_source", NULL, 1, 0, 0, 0, 1, {{0, LEXER_INVALID_SOURCE, 0}}},
    {"null_position", "abc", 3, 0, 0, 1, 1, {{0, LEXER_INVALID_ARGUMENT, 0}}},
    {"null_before_argument", NULL, 0, 0, 0, 1, 1, {{0, LEXER_INVALID_SOURCE, 0}}},
    {"argument_before_eof", "", 0, 0, 0, 1, 1, {{0, LEXER_INVALID_ARGUMENT, 0}}},
    {"null_before_eof", NULL, 0, 0, 0, 0, 1, {{0, LEXER_INVALID_SOURCE, 0}}},
    {"embedded_zero", (const char *)bytes, sizeof bytes, 1, 0, 0, 1, {{0, 1, 2}}},
    {"unsigned_byte", (const char *)bytes, sizeof bytes, 2, 0, 0, 1, {{0xFF, 1, 3}}},
    {"mismatch", "abc", 3, 0, 0, 0, 1, {{'b', 0, 0}}},
    {"multiple",
     "ab",
     2,
     0,
     0,
     0,
     5,
     {{'x', 0, 0}, {'a', 1, 1}, {'b', 1, 2}, {0, EOF, 2}, {0, EOF, 2}}},
};

static const Case peek_n_ahead_cases[] = {
    {"zero_distance", "abcd", 4, 1, 0, 0, 1, {{0, 'b', 1}}},
    {"one_ahead", "abcd", 4, 1, 1, 0, 1, {{0, 'c', 1}}},
    {"multiple_ahead", "abcd", 4, 1, 2, 0, 1, {{0, 'd', 1}}},
    {"exact_end", "abcd", 4, 1, 3, 0, 1, {{0, LEXER_OUT_OF_BOUNDS, 1}}},
    {"past_end", "abcd", 4, 1, 4, 0, 1, {{0, LEXER_OUT_OF_BOUNDS, 1}}},
    {"last_byte", "abcd", 4, 3, 0, 0, 1, {{0, 'd', 3}}},
    {"past_last_byte", "abcd", 4, 3, 1, 0, 1, {{0, LEXER_OUT_OF_BOUNDS, 3}}},
    {"position_at_end", "abcd", 4, 4, 0, 0, 1, {{0, EOF, 4}}},
    {"position_past_end", "abcd", 4, 5, 0, 0, 1, {{0, EOF, 5}}},
    {"eof_before_lookahead", "abcd", 4, 4, MAX_POSITION, 0, 1, {{0, EOF, 4}}},
    {"overflowing_distance", "abcd", 4, 1, MAX_POSITION, 0, 1, {{0, LEXER_OUT_OF_BOUNDS, 1}}},
    {"maximum_position", "abcd", 4, MAX_POSITION, 2, 0, 1, {{0, EOF, MAX_POSITION}}},
    {"empty", "", 0, 0, 0, 0, 1, {{0, EOF, 0}}},
    {"null_source", NULL, 1, 0, 0, 0, 1, {{0, LEXER_INVALID_SOURCE, 0}}},
    {"null_before_eof", NULL, 0, 0, MAX_POSITION, 0, 1, {{0, LEXER_INVALID_SOURCE, 0}}},
    {"embedded_zero", (const char *)bytes, sizeof bytes, 0, 1, 0, 1, {{0, 0, 0}}},
    {"unsigned_byte", (const char *)bytes, sizeof bytes, 0, 2, 0, 1, {{0, 255, 0}}},
};

/* Explicit lengths include embedded zero bytes and exclude string terminators. */
static const Case skip_whitespace_cases[] = {
    {"null_source", NULL, 0, 0, 0, 0, 1, {{0, LEXER_INVALID_SOURCE, 0}}},
    {"null_position", "abc", 3, 0, 0, 1, 1, {{0, LEXER_INVALID_ARGUMENT, 0}}},
    {"null_before_argument", NULL, 0, 0, 0, 1, 1, {{0, LEXER_INVALID_SOURCE, 0}}},
    {"empty_source", "", 0, 0, 0, 0, 1, {{0, EOF, 0}}},
    {"no_whitespace", "abc", 3, 0, 0, 0, 1, {{0, 'a', 0}}},
    {"space", " abc", 4, 0, 0, 0, 1, {{0, 'a', 1}}},
    {"tab", "\tabc", 4, 0, 0, 0, 1, {{0, 'a', 1}}},
    {"newline", "\nabc", 4, 0, 0, 0, 1, {{0, 'a', 1}}},
    {"carriage_return", "\rabc", 4, 0, 0, 0, 1, {{0, 'a', 1}}},
    {"form_feed", "\fabc", 4, 0, 0, 0, 1, {{0, 'a', 1}}},
    {"vertical_tab", "\vabc", 4, 0, 0, 0, 1, {{0, 'a', 1}}},
    {"multiple_spaces", "   abc", 6, 0, 0, 0, 1, {{0, 'a', 3}}},
    {"mixed_whitespace", " \t\n\r\f\vabc", 9, 0, 0, 0, 1, {{0, 'a', 6}}},
    {"only_space", " ", 1, 0, 0, 0, 1, {{0, EOF, 1}}},
    {"only_spaces", "   ", 3, 0, 0, 0, 1, {{0, EOF, 3}}},
    {"only_mixed_whitespace", " \t\n\r\f\v", 6, 0, 0, 0, 1, {{0, EOF, 6}}},
    {"stop_at_first_byte", "  a  b", 6, 0, 0, 0, 1, {{0, 'a', 2}}},
    {"middle_whitespace", "abc   def", 9, 3, 0, 0, 1, {{0, 'd', 6}}},
    {"trailing_whitespace", "abc   ", 6, 3, 0, 0, 1, {{0, EOF, 6}}},
    {"middle_byte", "abc", 3, 1, 0, 0, 1, {{0, 'b', 1}}},
    {"end_of_source", "abc", 3, 3, 0, 0, 1, {{0, EOF, 3}}},
    {"past_end", "abc", 3, 4, 0, 0, 1, {{0, EOF, 4}}},
    {"maximum_position", "abc", 3, MAX_POSITION, 0, 0, 1, {{0, EOF, MAX_POSITION}}},
    {"zero_length", "abc", 0, 0, 0, 0, 1, {{0, EOF, 0}}},
    {"limited_length", "   abc", 2, 0, 0, 0, 1, {{0, EOF, 2}}},
    {"backspace", "\x08", 1, 0, 0, 0, 1, {{0, 8, 0}}},
    {"after_whitespace_range", "\x0E", 1, 0, 0, 0, 1, {{0, 14, 0}}},
    {"before_space", "\x1F", 1, 0, 0, 0, 1, {{0, 31, 0}}},
    {"after_space", "\x21", 1, 0, 0, 0, 1, {{0, 33, 0}}},
    {"delete_byte", "\x7F", 1, 0, 0, 0, 1, {{0, 127, 0}}},
    {"high_bit", "\x80", 1, 0, 0, 0, 1, {{0, 128, 0}}},
    {"unsigned_byte", "\xFF", 1, 0, 0, 0, 1, {{0, 255, 0}}},
    {"zero_byte", "\0", 1, 0, 0, 0, 1, {{0, 0, 0}}},
    {"spaces_before_zero", "  \0abc", 6, 0, 0, 0, 1, {{0, 0, 2}}},
    {"spaces_before_unsigned_byte", "  \xFF", 3, 0, 0, 0, 1, {{0, 255, 2}}},
    {"spaces_before_control_byte", "  \x0E", 3, 0, 0, 0, 1, {{0, 14, 2}}},
    {"spaces_before_nonbreaking_space", "  \xA0", 3, 0, 0, 0, 1, {{0, 160, 2}}},
};

enum Operation
{
    PEEK,
    ADVANCE,
    MATCH,
    LOOKAHEAD,
    SKIP_WHITESPACE
};

static void run_case(const Case *test, enum Operation operation, const char *name)
{
    /* Arrange */
    size_t position = test->position;
    size_t step;
    for (step = 0; step < test->step_count; ++step)
    {
        const Step *expected = &test->steps[step];
        size_t *argument = test->null_position ? NULL : &position;
        int result;
        /* Act */
        switch (operation)
        {
        case PEEK:
            result = lexer_peek(test->source, test->length, position);
            break;
        case ADVANCE:
            result = lexer_advance(test->source, test->length, argument);
            break;
        case MATCH:
            result = lexer_match(test->source, test->length, argument, expected->byte);
            break;
        case SKIP_WHITESPACE:
            result = lexer_skip_whitespace(test->source, test->length, argument);
            break;
        case LOOKAHEAD:
            result = lexer_peek_n_ahead(test->source, test->length, position, test->distance);
            break;
        default:
            exit(EXIT_FAILURE);
        }
        /* Assert */
        if (result != expected->result || position != expected->position)
        {
            fprintf(stderr, "%s step %zu: expected result %d, position %zu; got %d, %zu\n", name,
                    step + 1, expected->result, expected->position, result, position);
            exit(EXIT_FAILURE);
        }
    }
    printf("%s passed\n", name);
}

static const struct
{
    const char *name;
    const char *source;
    size_t length, position;
    int null_lexer, null_token, result;
    size_t final_position, start, token_length;
    size_t line, column, final_line, final_column, token_line, token_column;
} token_cases[] = {
    {"identifier", "abc", 3, 0, 0, 0, 0, 3, 0, 3, 7, 9, 7, 12, 7, 9},
    {"whitespace", " \t\n\r\f\va", 7, 0, 0, 0, 0, 7, 6, 1, 7, 9, 8, 5, 8, 4},
    {"embedded_zero", (const char *)bytes, 3, 1, 0, 0, LEXER_LEXICAL_ERROR, 1, 0, 0, 7, 9, 7, 9, 0,
     0},
    {"unsigned_byte", (const char *)bytes, 3, 2, 0, 0, LEXER_LEXICAL_ERROR, 2, 0, 0, 7, 9, 7, 9, 0,
     0},
    {"empty", "", 0, 0, 0, 0, EOF, 0, 0, 0, 7, 9, 7, 9, 7, 9},
    {"end", "abc", 3, 3, 0, 0, EOF, 3, 3, 0, 7, 9, 7, 9, 7, 9},
    {"past_end", "abc", 3, MAX_POSITION, 0, 0, LEXER_OUT_OF_BOUNDS, MAX_POSITION, 0, 0, 7, 9, 7, 9,
     0, 0},
    {"trailing_whitespace", "a  ", 3, 1, 0, 0, EOF, 3, 3, 0, 7, 9, 7, 11, 7, 11},
    {"limited_length", "  a", 2, 0, 0, 0, EOF, 2, 2, 0, 7, 9, 7, 11, 7, 11},
    {"null_lexer", "a", 1, 0, 1, 0, LEXER_INVALID_ARGUMENT, 0, 0, 0, 7, 9, 7, 9, 0, 0},
    {"null_source", NULL, 0, 0, 0, 0, LEXER_INVALID_SOURCE, 0, 0, 0, 7, 9, 7, 9, 0, 0},
    {"source_before_token", NULL, 0, 0, 0, 1, LEXER_INVALID_SOURCE, 0, 0, 0, 7, 9, 7, 9, 0, 0},
    {"null_token", " a", 2, 0, 0, 1, LEXER_INVALID_ARGUMENT, 0, 0, 0, 7, 9, 7, 9, 0, 0},
    {"one_past_end", "a", 1, 2, 0, 0, LEXER_OUT_OF_BOUNDS, 2, 0, 0, 1, 1, 1, 1, 0, 0},
    {"crlf", "\r\na", 3, 0, 0, 0, 0, 3, 2, 1, 1, 1, 2, 2, 2, 1},
    {"trailing_newlines", "\n\n", 2, 0, 0, 0, EOF, 2, 2, 0, 1, 1, 3, 1, 3, 1},
    {"tab_and_cr", "\t\ra", 3, 0, 0, 0, 0, 3, 2, 1, 1, 1, 1, 4, 1, 3},
    {"column_overflow", "a", 1, 0, 0, 0, LEXER_OUT_OF_BOUNDS, 0, 0, 0, 1, MAX_POSITION, 1,
     MAX_POSITION, 0, 0},
    {"line_overflow_after_space", " \n", 2, 0, 0, 0, LEXER_OUT_OF_BOUNDS, 0, 0, 0, MAX_POSITION, 1,
     MAX_POSITION, 1, 0, 0},
    {"column_overflow_after_space", " a", 2, 0, 0, 0, LEXER_OUT_OF_BOUNDS, 0, 0, 0, 1,
     MAX_POSITION - 1, 1, MAX_POSITION - 1, 0, 0},
    {"single_character", "Z", 1, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1, 2, 1, 1},
    {"whitespace_only", " \t\n\r\f\v", 6, 0, 0, 0, EOF, 6, 6, 0, 1, 1, 2, 4, 2, 4},
    {"newline_handling", "\na", 2, 0, 0, 0, 0, 2, 1, 1, 4, 8, 5, 2, 5, 1},
    {"multiline_whitespace", " \n\t\n  x", 7, 0, 0, 0, 0, 7, 6, 1, 1, 1, 3, 4, 3, 3},
};

typedef struct
{
    int result;
    enum token_type type;
    unsigned char value;
    size_t start, length, line, column, position, final_line, final_column;
} TokenStep;

/* No terminator or spare byte is part of this source array. */
static const unsigned char token_buffer[] = {'A', '+', '1'};
/* Independent expected token kinds; sizeof excludes the C terminator. */
#define SINGLE(name, text, kind, first)                                                            \
    {                                                                                              \
        name, text, sizeof(text) - 1, 2,                                                           \
        {                                                                                          \
            {0, kind, first, 0, sizeof(text) - 1, 1, 1, sizeof(text) - 1, 1, sizeof(text)},        \
            {                                                                                      \
                EOF, TOKEN_EOF, 0, sizeof(text) - 1, 0, 1, sizeof(text), sizeof(text) - 1, 1,      \
                    sizeof(text)                                                                   \
            }                                                                                      \
        }                                                                                          \
    }
#define STEP(kind, byte, start, end)                                                               \
    {                                                                                              \
        0, kind, byte, start, end - start, 1, start + 1, end, 1, end + 1                           \
    }
static const struct
{
    const char *name, *source;
    size_t length, step_count;
    TokenStep steps[40];
} token_sequences[] = {
    SINGLE("keyword_bool", "bool", TOKEN_KW_BOOL, 'b'),
    SINGLE("keyword_break", "break", TOKEN_KW_BREAK, 'b'),
    SINGLE("keyword_char", "char", TOKEN_KW_CHAR, 'c'),
    SINGLE("keyword_continue", "continue", TOKEN_KW_CONTINUE, 'c'),
    SINGLE("keyword_else", "else", TOKEN_KW_ELSE, 'e'),
    SINGLE("keyword_false", "false", TOKEN_KW_FALSE, 'f'),
    SINGLE("keyword_float32", "float32", TOKEN_KW_FLOAT32, 'f'),
    SINGLE("keyword_float64", "float64", TOKEN_KW_FLOAT64, 'f'),
    SINGLE("keyword_for", "for", TOKEN_KW_FOR, 'f'),
    SINGLE("keyword_if", "if", TOKEN_KW_IF, 'i'),
    SINGLE("keyword_int8", "int8", TOKEN_KW_INT8, 'i'),
    SINGLE("keyword_int16", "int16", TOKEN_KW_INT16, 'i'),
    SINGLE("keyword_int32", "int32", TOKEN_KW_INT32, 'i'),
    SINGLE("keyword_int64", "int64", TOKEN_KW_INT64, 'i'),
    SINGLE("keyword_return", "return", TOKEN_KW_RETURN, 'r'),
    SINGLE("keyword_string", "string", TOKEN_KW_STRING, 's'),
    SINGLE("keyword_true", "true", TOKEN_KW_TRUE, 't'),
    SINGLE("keyword_uint8", "uint8", TOKEN_KW_UINT8, 'u'),
    SINGLE("keyword_uint16", "uint16", TOKEN_KW_UINT16, 'u'),
    SINGLE("keyword_uint32", "uint32", TOKEN_KW_UINT32, 'u'),
    SINGLE("keyword_uint64", "uint64", TOKEN_KW_UINT64, 'u'),
    SINGLE("keyword_var", "var", TOKEN_KW_VAR, 'v'),
    SINGLE("keyword_void", "void", TOKEN_KW_VOID, 'v'),
    SINGLE("keyword_while", "while", TOKEN_KW_WHILE, 'w'),
    SINGLE("reserved_class", "class", TOKEN_RESERVED_CLASS, 'c'),
    SINGLE("reserved_import", "import", TOKEN_RESERVED_IMPORT, 'i'),
    SINGLE("identifier_underscore", "_", TOKEN_IDENTIFIER, '_'),
    SINGLE("identifier_digits", "_x2", TOKEN_IDENTIFIER, '_'),
    SINGLE("identifier_case", "Return", TOKEN_IDENTIFIER, 'R'),
    SINGLE("identifier_keyword_prefix", "returnValue", TOKEN_IDENTIFIER, 'r'),
    SINGLE("identifier_reserved_case", "Class", TOKEN_IDENTIFIER, 'C'),
    SINGLE("identifier_reserved_prefix", "className", TOKEN_IDENTIFIER, 'c'),
    SINGLE("identifier_import_prefix", "importValue", TOKEN_IDENTIFIER, 'i'),
    SINGLE("identifier_unreserved", "borrow", TOKEN_IDENTIFIER, 'b'),
    SINGLE("identifier_no_int_alias", "int", TOKEN_IDENTIFIER, 'i'),
    SINGLE("integer_zero", "0", TOKEN_INTEGER, '0'),
    SINGLE("integer_leading_zeros", "0012", TOKEN_INTEGER, '0'),
    SINGLE("integer_no_range_limit", "999999999999999999999999999999999", TOKEN_INTEGER, '9'),
    SINGLE("float_fraction", "1.25", TOKEN_FLOAT, '1'),
    SINGLE("float_exponent", "1e3", TOKEN_FLOAT, '1'),
    SINGLE("float_positive_exponent", "001E+03", TOKEN_FLOAT, '0'),
    SINGLE("float_fraction_exponent", "1.25e-2", TOKEN_FLOAT, '1'),
    SINGLE("operator_plus", "+", TOKEN_PLUS, '+'),
    SINGLE("operator_minus", "-", TOKEN_MINUS, '-'),
    SINGLE("operator_star", "*", TOKEN_STAR, '*'),
    SINGLE("operator_slash", "/", TOKEN_SLASH, '/'),
    SINGLE("operator_percent", "%", TOKEN_PERCENT, '%'),
    SINGLE("operator_not", "!", TOKEN_NOT, '!'),
    SINGLE("operator_assign", "=", TOKEN_ASSIGN, '='),
    SINGLE("operator_equal", "==", TOKEN_EQUAL, '='),
    SINGLE("operator_not_equal", "!=", TOKEN_NOT_EQUAL, '!'),
    SINGLE("operator_less", "<", TOKEN_LESS, '<'),
    SINGLE("operator_less_equal", "<=", TOKEN_LESS_EQUAL, '<'),
    SINGLE("operator_greater", ">", TOKEN_GREATER, '>'),
    SINGLE("operator_greater_equal", ">=", TOKEN_GREATER_EQUAL, '>'),
    SINGLE("operator_and", "&&", TOKEN_AND, '&'),
    SINGLE("operator_or", "||", TOKEN_OR, '|'),
    SINGLE("punctuation_dot", ".", TOKEN_DOT, '.'),
    SINGLE("punctuation_comma", ",", TOKEN_COMMA, ','),
    SINGLE("punctuation_semicolon", ";", TOKEN_SEMICOLON, ';'),
    SINGLE("punctuation_left_paren", "(", TOKEN_LEFT_PAREN, '('),
    SINGLE("punctuation_right_paren", ")", TOKEN_RIGHT_PAREN, ')'),
    SINGLE("punctuation_left_brace", "{", TOKEN_LEFT_BRACE, '{'),
    SINGLE("punctuation_right_brace", "}", TOKEN_RIGHT_BRACE, '}'),
    SINGLE("punctuation_left_bracket", "[", TOKEN_LEFT_BRACKET, '['),
    SINGLE("punctuation_right_bracket", "]", TOKEN_RIGHT_BRACKET, ']'),
    {"dot_boundaries",
     "1.member .5 1. 1.2.3",
     20,
     10,
     {STEP(TOKEN_INTEGER, '1', 0, 1), STEP(TOKEN_DOT, '.', 1, 2), STEP(TOKEN_IDENTIFIER, 'm', 2, 8),
      STEP(TOKEN_DOT, '.', 9, 10), STEP(TOKEN_INTEGER, '5', 10, 11),
      STEP(TOKEN_INTEGER, '1', 12, 13), STEP(TOKEN_DOT, '.', 13, 14),
      STEP(TOKEN_FLOAT, '1', 15, 18), STEP(TOKEN_DOT, '.', 18, 19),
      STEP(TOKEN_INTEGER, '3', 19, 20)}},
    {"comment_identifier_boundary",
     "ab/**/cd",
     8,
     2,
     {STEP(TOKEN_IDENTIFIER, 'a', 0, 2), STEP(TOKEN_IDENTIFIER, 'c', 6, 8)}},
    {"comment_sign_boundary",
     "+/**/+ - -",
     10,
     4,
     {STEP(TOKEN_PLUS, '+', 0, 1), STEP(TOKEN_PLUS, '+', 5, 6), STEP(TOKEN_MINUS, '-', 7, 8),
      STEP(TOKEN_MINUS, '-', 9, 10)}},
    {"comment_number_boundary",
     "12/**/abc",
     9,
     2,
     {STEP(TOKEN_INTEGER, '1', 0, 2), STEP(TOKEN_IDENTIFIER, 'a', 6, 9)}},
    {"comment_non_nesting", "/* outer /* inner */x", 21, 1, {STEP(TOKEN_IDENTIFIER, 'x', 20, 21)}},
    {"comment_quotes_operators", "/* \"' ++ -- */x", 15, 1, {STEP(TOKEN_IDENTIFIER, 'x', 14, 15)}},
    {"comment_line_eof", "//end", 5, 1, {{EOF, TOKEN_EOF, 0, 5, 0, 1, 6, 5, 1, 6}}},
    {"comment_line_cr_not_terminator", "//a\rb", 5, 1, {{EOF, TOKEN_EOF, 0, 5, 0, 1, 6, 5, 1, 6}}},
    {"comment_crlf_and_trivia",
     " \t/**/ //x\r\n/*\na*/\tfoo",
     22,
     2,
     {{0, TOKEN_IDENTIFIER, 'f', 19, 3, 3, 5, 22, 3, 8},
      {EOF, TOKEN_EOF, 0, 22, 0, 3, 8, 22, 3, 8}}},
    {"comment_adjacent_empty", "/**//**/", 8, 1, {{EOF, TOKEN_EOF, 0, 8, 0, 1, 9, 8, 1, 9}}},
    {"comment_empty_line", "//\nx", 4, 1, {{0, TOKEN_IDENTIFIER, 'x', 3, 1, 2, 1, 4, 2, 2}}},
    {"comment_trailing_whitespace",
     "x /*a*/ \n",
     9,
     2,
     {STEP(TOKEN_IDENTIFIER, 'x', 0, 1), {EOF, TOKEN_EOF, 0, 9, 0, 2, 1, 9, 2, 1}}},
    {"operators_longest_match",
     "=== !== >== <== &&||",
     20,
     10,
     {STEP(TOKEN_EQUAL, '=', 0, 2), STEP(TOKEN_ASSIGN, '=', 2, 3), STEP(TOKEN_NOT_EQUAL, '!', 4, 6),
      STEP(TOKEN_ASSIGN, '=', 6, 7), STEP(TOKEN_GREATER_EQUAL, '>', 8, 10),
      STEP(TOKEN_ASSIGN, '=', 10, 11), STEP(TOKEN_LESS_EQUAL, '<', 12, 14),
      STEP(TOKEN_ASSIGN, '=', 14, 15), STEP(TOKEN_AND, '&', 16, 18), STEP(TOKEN_OR, '|', 18, 20)}},
    {"arrow_is_two_operators",
     "a->b",
     4,
     4,
     {STEP(TOKEN_IDENTIFIER, 'a', 0, 1), STEP(TOKEN_MINUS, '-', 1, 2),
      STEP(TOKEN_GREATER, '>', 2, 3), STEP(TOKEN_IDENTIFIER, 'b', 3, 4)}},
    {"function_tokens",
     "void f(){return 1e-2;}",
     22,
     9,
     {STEP(TOKEN_KW_VOID, 'v', 0, 4), STEP(TOKEN_IDENTIFIER, 'f', 5, 6),
      STEP(TOKEN_LEFT_PAREN, '(', 6, 7), STEP(TOKEN_RIGHT_PAREN, ')', 7, 8),
      STEP(TOKEN_LEFT_BRACE, '{', 8, 9), STEP(TOKEN_KW_RETURN, 'r', 9, 15),
      STEP(TOKEN_FLOAT, '1', 16, 20), STEP(TOKEN_SEMICOLON, ';', 20, 21),
      STEP(TOKEN_RIGHT_BRACE, '}', 21, 22)}},
    {"complete_identifier",
     "abc",
     3,
     3,
     {
         {0, TOKEN_IDENTIFIER, 'a', 0, 3, 1, 1, 3, 1, 4},
         {EOF, TOKEN_EOF, 0, 3, 0, 1, 4, 3, 1, 4},
         {EOF, TOKEN_EOF, 0, 3, 0, 1, 4, 3, 1, 4},
     }},
    {"intermediate_whitespace",
     "a \t b\nc",
     7,
     4,
     {
         {0, TOKEN_IDENTIFIER, 'a', 0, 1, 1, 1, 1, 1, 2},
         {0, TOKEN_IDENTIFIER, 'b', 4, 1, 1, 5, 5, 1, 6},
         {0, TOKEN_IDENTIFIER, 'c', 6, 1, 2, 1, 7, 2, 2},
         {EOF, TOKEN_EOF, 0, 7, 0, 2, 2, 7, 2, 2},
     }},
    {"trailing_whitespace_sequence",
     "a \n\t",
     4,
     3,
     {
         {0, TOKEN_IDENTIFIER, 'a', 0, 1, 1, 1, 1, 1, 2},
         {EOF, TOKEN_EOF, 0, 4, 0, 2, 2, 4, 2, 2},
         {EOF, TOKEN_EOF, 0, 4, 0, 2, 2, 4, 2, 2},
     }},
    {"non_null_terminated_source",
     (const char *)token_buffer,
     sizeof token_buffer,
     5,
     {
         {0, TOKEN_IDENTIFIER, 'A', 0, 1, 1, 1, 1, 1, 2},
         {0, TOKEN_PLUS, '+', 1, 1, 1, 2, 2, 1, 3},
         {0, TOKEN_INTEGER, '1', 2, 1, 1, 3, 3, 1, 4},
         {EOF, TOKEN_EOF, 0, 3, 0, 1, 4, 3, 1, 4},
         {EOF, TOKEN_EOF, 0, 3, 0, 1, 4, 3, 1, 4},
     }},
};

static bool same_position(struct source_position a, struct source_position b)
{
    return a.offset == b.offset && a.line == b.line && a.column == b.column;
}

static bool same_span(struct source_span a, struct source_span b)
{
    return a.source_id == b.source_id && same_position(a.start, b.start) &&
           same_position(a.end, b.end);
}

static void run_token_sequence(size_t index, const char *name)
{
    /* Arrange: keep the same lexer and output token across calls. */
    struct lexer lexer = {
        token_sequences[index].source, token_sequences[index].length, 17, {0, 1, 1}};
    struct token token = {0};
    size_t step;
    for (step = 0; step < token_sequences[index].step_count; ++step)
    {
        const TokenStep *expected = &token_sequences[index].steps[step];
        struct source_span span = {
            17,
            {expected->start, expected->line, expected->column},
            {expected->position, expected->final_line, expected->final_column}};
        /* Act */
        int result = lexer_next_token(&lexer, &token, NULL);
        /* Assert: endpoints come from independent fixture values. */
        if (result != expected->result || token.type != expected->type ||
            token.value != expected->value || !same_span(token.span, span) ||
            token.span.end.offset - token.span.start.offset != expected->length ||
            !same_position(lexer.position, span.end) || lexer.source_id != 17 ||
            lexer.source != token_sequences[index].source ||
            lexer.length != token_sequences[index].length)
        {
            fprintf(stderr, "%s step %zu: unexpected status, span or state\n", name, step + 1);
            exit(EXIT_FAILURE);
        }
    }
    printf("%s passed\n", name);
}

static void run_token_case(size_t index, const char *name)
{
    /* Arrange: every sentinel span field differs from emitted coordinates. */
    struct lexer lexer = {
        token_cases[index].source,
        token_cases[index].length,
        29,
        {token_cases[index].position, token_cases[index].line, token_cases[index].column}};
    struct token token = {TOKEN_STRING, {UINT32_MAX, {8, 11, 13}, {19, 23, 31}}, 42};
    struct token before = token;
    struct source_position final = {token_cases[index].final_position,
                                    token_cases[index].final_line, token_cases[index].final_column};
    int result;
    /* Act */
    result = lexer_next_token(token_cases[index].null_lexer ? NULL : &lexer,
                              token_cases[index].null_token ? NULL : &token, NULL);
    /* Assert */
    if (result != token_cases[index].result || !same_position(lexer.position, final) ||
        lexer.source != token_cases[index].source || lexer.source_id != 29 ||
        lexer.length != token_cases[index].length)
        goto failure;
    if (result != 0 && result != EOF)
    {
        if (token.type != before.type || !same_span(token.span, before.span) ||
            token.value != before.value)
            goto failure;
    }
    else
    {
        struct source_span expected = {29,
                                       {token_cases[index].start, token_cases[index].token_line,
                                        token_cases[index].token_column},
                                       {token_cases[index].final_position,
                                        token_cases[index].final_line,
                                        token_cases[index].final_column}};
        if (token.type != (result == EOF ? TOKEN_EOF : TOKEN_IDENTIFIER) ||
            !same_span(token.span, expected) ||
            token.span.end.offset - token.span.start.offset != token_cases[index].token_length ||
            token.value !=
                (result == EOF
                     ? 0
                     : (unsigned char)token_cases[index].source[token_cases[index].start]))
            goto failure;
        if (result == EOF)
        {
            before = token;
            if (lexer_next_token(&lexer, &token, NULL) != EOF ||
                !same_position(lexer.position, final) || lexer.source_id != 29 ||
                lexer.source != token_cases[index].source ||
                lexer.length != token_cases[index].length || token.type != before.type ||
                !same_span(token.span, before.span) || token.value != 0)
                goto failure;
        }
    }
    printf("%s passed\n", name);
    return;
failure:
    fprintf(stderr, "%s: unexpected status, state or token fields\n", name);
    exit(EXIT_FAILURE);
}

#define CHECK(condition)                                                                           \
    do                                                                                             \
    {                                                                                              \
        if (!(condition))                                                                          \
        {                                                                                          \
            fprintf(stderr, "%s:%d: FAIL: %s\n", __FILE__, __LINE__, #condition);                  \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

static void check_source_identity(void)
{
    /* Arrange: separate caller-owned snapshots, including identical contents. */
    const char first[] = {'x'};
    const char second[] = {'x'};
    struct lexer a = {first, sizeof first, 0, {0, 1, 1}};
    struct lexer b = {second, sizeof second, UINT32_MAX, {0, 1, 1}};
    struct token ta = {0}, tb = {0};
    /* Act */
    int ra = lexer_next_token(&a, &ta, NULL);
    int rb = lexer_next_token(&b, &tb, NULL);
    /* Assert: equal offsets/text must not conflate distinct identities. */
    CHECK(ra == 0 && rb == 0);
    CHECK(ta.span.source_id == 0 && tb.span.source_id == UINT32_MAX);
    CHECK(ta.value == 'x' && tb.value == 'x');
    CHECK(same_position(ta.span.start, (struct source_position){0, 1, 1}));
    CHECK(same_position(tb.span.start, (struct source_position){0, 1, 1}));
    CHECK(same_position(ta.span.end, (struct source_position){1, 1, 2}));
    CHECK(same_position(tb.span.end, (struct source_position){1, 1, 2}));
    CHECK(a.source == first && b.source == second);
    /* Act / Assert: EOF retains each identity and has identical endpoints. */
    CHECK(lexer_next_token(&a, &ta, NULL) == EOF);
    CHECK(lexer_next_token(&b, &tb, NULL) == EOF);
    CHECK(ta.span.source_id == 0 && tb.span.source_id == UINT32_MAX);
    CHECK(same_position(ta.span.start, (struct source_position){1, 1, 2}));
    CHECK(same_position(tb.span.start, (struct source_position){1, 1, 2}));
    CHECK(same_position(ta.span.start, ta.span.end));
    CHECK(same_position(tb.span.start, tb.span.end));
}

static void check_multiline_span(void)
{
    /* Arrange: a consumer can cover multiple tokens without a lexer-owned type. */
    const char source[] = "  a\r\nb\n";
    struct lexer lexer = {source, sizeof source - 1, 31, {0, 1, 1}};
    struct token first = {0}, last = {0}, eof = {0};
    /* Act */
    int r1 = lexer_next_token(&lexer, &first, NULL);
    int r2 = lexer_next_token(&lexer, &last, NULL);
    int r3 = lexer_next_token(&lexer, &eof, NULL);
    struct source_span covering = {first.span.source_id, first.span.start, last.span.end};
    /* Assert: start column 3 exceeds end column 2; offsets
     * determine length, not line/column subtraction. Check exact source slice. */
    CHECK(r1 == 0 && r2 == 0 && r3 == EOF);
    CHECK(first.value == 'a' && last.value == 'b');
    CHECK(same_span(first.span, (struct source_span){31, {2, 1, 3}, {3, 1, 4}}));
    CHECK(same_span(last.span, (struct source_span){31, {5, 2, 1}, {6, 2, 2}}));
    CHECK(same_span(covering, (struct source_span){31, {2, 1, 3}, {6, 2, 2}}));
    CHECK(covering.end.offset - covering.start.offset == 4);
    CHECK(memcmp(source + covering.start.offset, "a\r\nb", 4) == 0);
    CHECK(same_span(eof.span, (struct source_span){31, {7, 3, 1}, {7, 3, 1}}));
    CHECK(same_position(lexer.position, (struct source_position){7, 3, 1}));
    /* Earlier tokens are independent value snapshots, not aliases of cursor. */
    CHECK(same_position(first.span.end, (struct source_position){3, 1, 4}));
}

typedef struct
{
    const char *name, *source;
    size_t length, successful_tokens;
    int status;
    enum lexer_error_kind kind;
    struct source_position start, end;
} FailureCase;

#define BAD(name, text, skip, kind, start, end)                                                    \
    {                                                                                              \
        name, text, sizeof(text) - 1, skip, LEXER_LEXICAL_ERROR, kind, {start, 1, start + 1},      \
        {                                                                                          \
            end, 1, end + 1                                                                        \
        }                                                                                          \
    }
static const FailureCase failure_cases[] = {
    BAD("increment", "a++b", 1, LEXER_ERROR_FORBIDDEN_OPERATOR, 1, 3),
    BAD("decrement", "a--b", 1, LEXER_ERROR_FORBIDDEN_OPERATOR, 1, 3),
    BAD("triple_plus", "a+++b", 1, LEXER_ERROR_FORBIDDEN_OPERATOR, 1, 3),
    BAD("single_and", "&", 0, LEXER_ERROR_UNSUPPORTED_CHARACTER, 0, 1),
    BAD("single_or", "|", 0, LEXER_ERROR_UNSUPPORTED_CHARACTER, 0, 1),
    BAD("colon", "a::b", 1, LEXER_ERROR_UNSUPPORTED_CHARACTER, 1, 2),
    BAD("question", "?", 0, LEXER_ERROR_UNSUPPORTED_CHARACTER, 0, 1),
    BAD("annotation", "@", 0, LEXER_ERROR_UNSUPPORTED_CHARACTER, 0, 1),
    BAD("tilde", "~", 0, LEXER_ERROR_UNSUPPORTED_CHARACTER, 0, 1),
    BAD("backslash", "\\", 0, LEXER_ERROR_UNSUPPORTED_CHARACTER, 0, 1),
    BAD("nul", "a\0z", 1, LEXER_ERROR_INVALID_BYTE, 1, 2),
    BAD("non_ascii", "\x80", 0, LEXER_ERROR_INVALID_BYTE, 0, 1),
    BAD("utf8_bom", "\xEF\xBB\xBF", 0, LEXER_ERROR_INVALID_BYTE, 0, 1),
    BAD("utf16_bom", "\xFF\xFE", 0, LEXER_ERROR_INVALID_BYTE, 0, 1),
    BAD("line_comment_nul", "//a\0b", 0, LEXER_ERROR_INVALID_BYTE, 3, 4),
    BAD("block_comment_del", "/*\x7F*/", 0, LEXER_ERROR_INVALID_BYTE, 2, 3),
    BAD("unterminated_empty_block", "/*", 0, LEXER_ERROR_UNTERMINATED_COMMENT, 0, 2),
    BAD("unterminated_star", "/**", 0, LEXER_ERROR_UNTERMINATED_COMMENT, 0, 3),
    BAD("unterminated_after_trivia", " /**/ /*x", 0, LEXER_ERROR_UNTERMINATED_COMMENT, 6, 9),
    {"unterminated_multiline",
     "/*a\nb",
     5,
     0,
     LEXER_LEXICAL_ERROR,
     LEXER_ERROR_UNTERMINATED_COMMENT,
     {0, 1, 1},
     {5, 2, 2}},
    {"invalid_after_multiline",
     "/*a\n*/\t@",
     8,
     0,
     LEXER_LEXICAL_ERROR,
     LEXER_ERROR_UNSUPPORTED_CHARACTER,
     {7, 2, 4},
     {8, 2, 5}},
    BAD("number_hex", "0x10", 0, LEXER_ERROR_MALFORMED_NUMBER, 0, 4),
    BAD("number_separator", "1_000", 0, LEXER_ERROR_MALFORMED_NUMBER, 0, 5),
    BAD("number_suffix", "123abc", 0, LEXER_ERROR_MALFORMED_NUMBER, 0, 6),
    BAD("number_exponent_empty", "1e", 0, LEXER_ERROR_MALFORMED_NUMBER, 0, 2),
    BAD("number_exponent_sign", "1e+;", 0, LEXER_ERROR_MALFORMED_NUMBER, 0, 3),
    BAD("number_exponent_minus", "1E-", 0, LEXER_ERROR_MALFORMED_NUMBER, 0, 3),
    BAD("number_exponent_suffix", "1e+abc;", 0, LEXER_ERROR_MALFORMED_NUMBER, 0, 6),
    BAD("number_float_suffix", "1.25e-2f", 0, LEXER_ERROR_MALFORMED_NUMBER, 0, 8),
    BAD("number_repeated_exponent", "1e2e3+", 0, LEXER_ERROR_MALFORMED_NUMBER, 0, 5),
    BAD("number_bad_before_dot", "12abc.3", 0, LEXER_ERROR_MALFORMED_NUMBER, 0, 5),
    BAD("number_bad_before_space", "12abc x", 0, LEXER_ERROR_MALFORMED_NUMBER, 0, 5),
    BAD("number_bad_before_comment", "1e/*x*/", 0, LEXER_ERROR_MALFORMED_NUMBER, 0, 2),
    BAD("number_double_sign", "1e++2", 0, LEXER_ERROR_MALFORMED_NUMBER, 0, 3),
    BAD("number_invalid_exponent_byte", "1e\0", 0, LEXER_ERROR_INVALID_BYTE, 2, 3),
    BAD("number_first_error_before_invalid_byte", "123abc\0", 0, LEXER_ERROR_MALFORMED_NUMBER, 0,
        6),
    BAD("number_first_error_before_invalid_exponent_suffix", "1e+abc\0", 0,
        LEXER_ERROR_MALFORMED_NUMBER, 0, 6),
    BAD("string_unknown_escape", "\"\\q\"", 0, LEXER_ERROR_UNKNOWN_ESCAPE, 1, 3),
    BAD("string_unicode_escape", "\"\\u0041\"", 0, LEXER_ERROR_UNKNOWN_ESCAPE, 1, 3),
    BAD("string_hex_escape", "\"\\x41\"", 0, LEXER_ERROR_UNKNOWN_ESCAPE, 1, 3),
    BAD("character_octal_escape", "'\\1'", 0, LEXER_ERROR_UNKNOWN_ESCAPE, 1, 3),
    BAD("string_dangling", "\"abc\\", 0, LEXER_ERROR_DANGLING_ESCAPE, 4, 5),
    BAD("character_dangling", "'\\", 0, LEXER_ERROR_DANGLING_ESCAPE, 1, 2),
    BAD("string_unclosed", "\"abc", 0, LEXER_ERROR_UNTERMINATED_LITERAL, 0, 4),
    BAD("character_unclosed", "'ab", 0, LEXER_ERROR_UNTERMINATED_LITERAL, 0, 3),
    BAD("string_lf", "\"abc\n", 0, LEXER_ERROR_UNTERMINATED_LITERAL, 0, 4),
    BAD("character_crlf", "'a\r\n", 0, LEXER_ERROR_UNTERMINATED_LITERAL, 0, 2),
    BAD("character_empty", "''", 0, LEXER_ERROR_CHARACTER_LENGTH, 0, 2),
    BAD("character_multiple", "'ab'", 0, LEXER_ERROR_CHARACTER_LENGTH, 0, 4),
    BAD("character_multiple_escapes", "'\\0\\n'", 0, LEXER_ERROR_CHARACTER_LENGTH, 0, 6),
    BAD("character_zero_then_digit", "'\\01'", 0, LEXER_ERROR_CHARACTER_LENGTH, 0, 5),
    BAD("character_error_before_length", "'ab\\q'", 0, LEXER_ERROR_UNKNOWN_ESCAPE, 3, 5),
    BAD("literal_first_error", "\"\\q\0", 0, LEXER_ERROR_UNKNOWN_ESCAPE, 1, 3),
    {"literal_after_multiline_trivia",
     "/*\n*/\t\"\\q\"",
     10,
     0,
     LEXER_LEXICAL_ERROR,
     LEXER_ERROR_UNKNOWN_ESCAPE,
     {7, 2, 5},
     {9, 2, 7}},
    {"escaped_lf",
     "\"\\\n",
     3,
     0,
     LEXER_LEXICAL_ERROR,
     LEXER_ERROR_LITERAL_CONTROL,
     {2, 1, 3},
     {3, 2, 1}},
};

static void run_failure_case(size_t index, const char *name)
{
    const FailureCase *test = &failure_cases[index];
    uint32_t ids[] = {7, UINT32_MAX};
    size_t id_index;
    for (id_index = 0; id_index < COUNT(ids); ++id_index)
    {
        /* Arrange: successful prefix tokens, then a stable error cursor. */
        struct lexer lexer = {test->source, test->length, ids[id_index], {0, 1, 1}};
        struct token token = {TOKEN_UNKNOWN, {0, {8, 9, 10}, {11, 12, 13}}, 42};
        struct lexer_diagnostic diagnostic = {LEXER_ERROR_INVALID_BYTE, {0, {0, 1, 1}, {0, 1, 1}}};
        struct token before;
        struct lexer saved;
        size_t step;
        for (step = 0; step < test->successful_tokens; ++step)
            CHECK(lexer_next_token(&lexer, &token, NULL) == 0);
        saved = lexer;
        before = token;
        /* Act / Assert: repeat and discard diagnostics without consuming error. */
        for (step = 0; step < 3; ++step)
        {
            CHECK(lexer_next_token(&lexer, &token, step == 2 ? NULL : &diagnostic) == test->status);
            CHECK(diagnostic.kind == test->kind);
            CHECK(same_span(diagnostic.span,
                            (struct source_span){ids[id_index], test->start, test->end}));
            CHECK(same_position(lexer.position, saved.position));
            CHECK(lexer.source == saved.source && lexer.length == saved.length &&
                  lexer.source_id == saved.source_id);
            CHECK(token.type == before.type && token.value == before.value &&
                  same_span(token.span, before.span));
        }
    }
    printf("%s passed\n", name);
}

static void check_invalid_byte_matrix(void)
{
    unsigned int byte;
    /* Independently enumerate forbidden source bytes in code and both comments. */
    for (byte = 0; byte <= 255; ++byte)
    {
        size_t context;
        if ((byte >= 32 && byte <= 126) || (byte >= 9 && byte <= 13))
            continue;
        for (context = 0; context < 3; ++context)
        {
            char source[] = {'/', context == 1 ? '/' : '*', (char)byte, '*', '/'};
            size_t start = context == 0 ? 0 : 2;
            struct lexer lexer = {
                context == 0 ? source + 2 : source, context == 0 ? 1 : sizeof source, 7, {0, 1, 1}};
            struct token token = {0};
            struct lexer_diagnostic diagnostic = {0};
            CHECK(lexer_next_token(&lexer, &token, &diagnostic) == LEXER_LEXICAL_ERROR);
            CHECK(diagnostic.kind == LEXER_ERROR_INVALID_BYTE);
            CHECK(same_span(
                diagnostic.span,
                (struct source_span){7, {start, 1, start + 1}, {start + 1, 1, start + 2}}));
            CHECK(lexer.position.offset == 0);
        }
    }
}

/* AS-LEX-008: independent mapping, including zero as successful decoded data. */
static void check_escape_decoder(void)
{
    const int spellings[] = {'\\', '"', '\'', 'n', 'r', 't', '0'};
    const int values[] = {92, 34, 39, 10, 13, 9, 0};
    int byte;
    for (byte = -1; byte <= 256; ++byte)
    {
        int expected = LEXER_LEXICAL_ERROR;
        size_t index;
        for (index = 0; index < COUNT(spellings); ++index)
            if (byte == spellings[index])
                expected = values[index];
        CHECK(lexer_decode_escape(byte) == expected);
    }
}

static void check_literal_bytes(void)
{
    int quote, escaped, byte;
    /* Arrange: every byte in both delimiters, raw and following backslash.
     * Explicit lengths preserve NUL and exact allocations need no terminator. */
    for (quote = 0; quote < 2; ++quote)
        for (escaped = 0; escaped < 2; ++escaped)
            for (byte = 0; byte <= 255; ++byte)
            {
                char delimiter = quote == 0 ? '"' : '\'';
                char source[] = {delimiter, escaped ? '\\' : (char)byte,
                                 escaped ? (char)byte : delimiter, delimiter};
                size_t length = escaped ? 4 : 3;
                size_t offending = escaped ? 2 : 1;
                bool invalid = byte < 9 || (byte > 13 && byte < 32) || byte >= 127;
                bool allowed_escape = byte == 92 || byte == 34 || byte == 39 || byte == 'n' ||
                                      byte == 'r' || byte == 't' || byte == '0';
                struct lexer lexer = {source, length, 7, {0, 1, 1}};
                struct token token = {0};
                struct lexer_diagnostic diagnostic = {0};
                int result;
                /* Matching raw delimiters and raw backslashes have separate fixtures. */
                if (!escaped && (byte == delimiter || byte == '\\'))
                    continue;
                result = lexer_next_token(&lexer, &token, &diagnostic);
                if (!invalid && byte >= 32 && (!escaped || allowed_escape))
                {
                    CHECK(result == 0);
                    CHECK(token.type == (quote == 0 ? TOKEN_STRING : TOKEN_CHARACTER));
                    CHECK(same_span(token.span,
                                    (struct source_span){7, {0, 1, 1}, {length, 1, length + 1}}));
                    CHECK(lexer_next_token(&lexer, &token, NULL) == EOF);
                }
                else
                {
                    struct source_position start = {offending, 1, offending + 1};
                    struct source_position end = {offending + 1, 1, offending + 2};
                    enum lexer_error_kind kind =
                        invalid ? LEXER_ERROR_INVALID_BYTE : LEXER_ERROR_LITERAL_CONTROL;
                    if (!invalid && !escaped && (byte == 10 || byte == 13))
                    {
                        kind = LEXER_ERROR_UNTERMINATED_LITERAL;
                        start = (struct source_position){0, 1, 1};
                        end = (struct source_position){1, 1, 2};
                    }
                    else if (!invalid && byte >= 32)
                    {
                        kind = LEXER_ERROR_UNKNOWN_ESCAPE;
                        start = (struct source_position){1, 1, 2};
                    }
                    else if (byte == 10)
                        end = (struct source_position){offending + 1, 2, 1};
                    CHECK(result == LEXER_LEXICAL_ERROR && diagnostic.kind == kind);
                    CHECK(same_span(diagnostic.span, (struct source_span){7, start, end}));
                    CHECK(lexer.position.offset == 0);
                }
            }
}

static void check_literal_sequences(void)
{
    /* Arrange: empty string, inert syntax, decoded NUL followed by content,
     * opposite quote, adjacent literals, then trivia and stable EOF. */
    const char source[] = "\"\"\"/* ++ -- // @ ${x} */\"'\"'\"\\0a\"'\\\\'\r\n\t";
    const size_t starts[] = {0, 2, 25, 28, 33};
    const size_t ends[] = {2, 25, 28, 33, 37};
    const enum token_type types[] = {TOKEN_STRING, TOKEN_STRING, TOKEN_CHARACTER, TOKEN_STRING,
                                     TOKEN_CHARACTER};
    struct lexer lexer = {source, sizeof source - 1, UINT32_MAX, {0, 1, 1}};
    struct token token = {0};
    struct lexer_diagnostic diagnostic = {LEXER_ERROR_UNKNOWN_ESCAPE, {7, {1, 2, 3}, {4, 5, 6}}};
    struct lexer_diagnostic saved = diagnostic;
    size_t index;
    for (index = 0; index < COUNT(types); ++index)
    {
        CHECK(lexer_next_token(&lexer, &token, &diagnostic) == 0);
        CHECK(token.type == types[index]);
        CHECK(token.value == (unsigned char)source[starts[index]]);
        CHECK(same_span(token.span, (struct source_span){UINT32_MAX,
                                                         {starts[index], 1, starts[index] + 1},
                                                         {ends[index], 1, ends[index] + 1}}));
    }
    for (index = 0; index < 2; ++index)
    {
        CHECK(lexer_next_token(&lexer, &token, &diagnostic) == EOF);
        CHECK(same_span(token.span, (struct source_span){UINT32_MAX, {40, 2, 2}, {40, 2, 2}}));
    }
    CHECK(diagnostic.kind == saved.kind && same_span(diagnostic.span, saved.span));
}

static void check_long_literals(void)
{
    /* Arrange: exact allocation, no terminator; length must not wrap a small
     * decoded counter (257 contents also must not become one character). */
    const size_t length = 65539;
    char *source = malloc(length);
    struct lexer lexer;
    struct token token = {0};
    struct lexer_diagnostic diagnostic = {0};
    CHECK(source != NULL);
    memset(source, 'a', length);
    source[0] = source[length - 1] = '"';
    lexer = (struct lexer){source, length, 7, {0, 1, 1}};
    CHECK(lexer_next_token(&lexer, &token, NULL) == 0);
    CHECK(token.type == TOKEN_STRING && token.span.end.offset == length);
    source[0] = source[258] = '\'';
    lexer = (struct lexer){source, 259, 7, {0, 1, 1}};
    CHECK(lexer_next_token(&lexer, &token, &diagnostic) == LEXER_LEXICAL_ERROR);
    CHECK(diagnostic.kind == LEXER_ERROR_CHARACTER_LENGTH);
    CHECK(same_span(diagnostic.span, (struct source_span){7, {0, 1, 1}, {259, 1, 260}}));
    free(source);
}

static void check_diagnostic_preservation(void)
{
    struct lexer lexer = {"/*x*/a", 6, 7, {0, 1, 1}};
    struct token token = {0};
    struct lexer_diagnostic diagnostic = {LEXER_ERROR_MALFORMED_NUMBER,
                                          {29, {8, 9, 10}, {11, 12, 13}}};
    struct lexer_diagnostic before = diagnostic;
    CHECK(lexer_next_token(&lexer, &token, &diagnostic) == 0);
    CHECK(lexer_next_token(&lexer, &token, &diagnostic) == EOF);
    CHECK(lexer_next_token(NULL, &token, &diagnostic) == LEXER_INVALID_ARGUMENT);
    CHECK(lexer_next_token(&lexer, NULL, &diagnostic) == LEXER_INVALID_ARGUMENT);
    lexer.source = NULL;
    CHECK(lexer_next_token(&lexer, NULL, &diagnostic) == LEXER_INVALID_SOURCE);
    lexer.source = "x";
    lexer.length = 1;
    CHECK(lexer_next_token(&lexer, &token, &diagnostic) == LEXER_OUT_OF_BOUNDS);
    lexer.position = (struct source_position){0, 0, 1};
    CHECK(lexer_next_token(&lexer, &token, &diagnostic) == LEXER_INVALID_ARGUMENT);
    lexer.position = (struct source_position){0, 1, 0};
    CHECK(lexer_next_token(&lexer, &token, &diagnostic) == LEXER_INVALID_ARGUMENT);
    CHECK(diagnostic.kind == before.kind && same_span(diagnostic.span, before.span));
}

static void check_scanner_overflow(void)
{
    const char *sources[] = {"/*x*/", "//x",  "abc",    "1.2",     "1e+",     "123abc", "==",
                             "++",    "@",    "\x80",   "\"abc\"", "'\\0'",   "\"\\q",  "\"\\",
                             "'ab'",  "\"\t", "\"\\\t", "\"\x80",  "\"\\\x80"};
    size_t index;
    for (index = 0; index < COUNT(sources); ++index)
    {
        size_t offset;
        for (offset = 0; offset < strlen(sources[index]); ++offset)
        {
            struct lexer lexer = {
                sources[index], strlen(sources[index]), 7, {0, 1, MAX_POSITION - offset}};
            struct token token = {TOKEN_UNKNOWN, {17, {8, 9, 10}, {11, 12, 13}}, 42};
            struct token before = token;
            struct lexer_diagnostic diagnostic = {LEXER_ERROR_MALFORMED_NUMBER,
                                                  {17, {8, 9, 10}, {11, 12, 13}}};
            struct lexer_diagnostic saved = diagnostic;
            CHECK(lexer_next_token(&lexer, &token, &diagnostic) == LEXER_OUT_OF_BOUNDS);
            CHECK(same_position(lexer.position,
                                (struct source_position){0, 1, MAX_POSITION - offset}));
            CHECK(token.type == before.type && token.value == before.value &&
                  same_span(token.span, before.span));
            CHECK(diagnostic.kind == saved.kind && same_span(diagnostic.span, saved.span));
        }
    }
    {
        struct lexer lexer = {"/*\n*/", 5, 7, {0, MAX_POSITION, 1}};
        struct token token = {0};
        CHECK(lexer_next_token(&lexer, &token, NULL) == LEXER_OUT_OF_BOUNDS);
        CHECK(same_position(lexer.position, (struct source_position){0, MAX_POSITION, 1}));
    }
}

/* Deterministic adversarial inputs with exact allocations for sanitizer runs.
 * This checks bounds/progress, not lexical correctness or a proof of safety. */
static void check_bounded_inputs(void)
{
    const char *prefixes[] = {"/*a\n*/x",        "//a\r\nx",      "returnValue", "1.25e-2",
                              "1e+abc;",         "&&||==!=<= >=", "\"//x\"",     "'x'",
                              "\"\\0a\\n\\\"\"", "'\\0'",         "\"\\q\"",     "'ab'",
                              "\"\\\r\n",        "\"\\\\\""};
    uint32_t random = 12345;
    size_t iteration;
    for (iteration = 0; iteration < 2048 + COUNT(prefixes) * 16; ++iteration)
    {
        size_t length = iteration % 16;
        char *source;
        size_t byte, step;
        struct lexer lexer;
        struct token token = {0};
        if (iteration < COUNT(prefixes) * 16)
        {
            size_t available = strlen(prefixes[iteration / 16]);
            if (length > available)
                length = available;
        }
        source = malloc(length == 0 ? 1 : length);
        CHECK(source != NULL);
        for (byte = 0; byte < length; ++byte)
        {
            random = random * UINT32_C(1664525) + UINT32_C(1013904223);
            source[byte] = iteration < COUNT(prefixes) * 16 ? prefixes[iteration / 16][byte]
                                                            : (char)(random >> 24);
        }
        lexer = (struct lexer){source, length, 7, {0, 1, 1}};
        for (step = 0; step <= length; ++step)
        {
            struct lexer_diagnostic diagnostic = {0};
            struct source_position before = lexer.position;
            int result = lexer_next_token(&lexer, &token, &diagnostic);
            if (result == 0)
            {
                CHECK(lexer.position.offset > before.offset && lexer.position.offset <= length);
                CHECK(token.span.source_id == 7 && token.span.start.offset >= before.offset);
                CHECK(token.span.start.offset < token.span.end.offset);
                CHECK(same_position(token.span.end, lexer.position));
            }
            else if (result == EOF)
            {
                CHECK(lexer.position.offset == length && token.type == TOKEN_EOF);
                CHECK(same_position(token.span.start, token.span.end));
                break;
            }
            else
            {
                CHECK(result == LEXER_LEXICAL_ERROR || result == LEXER_UNSUPPORTED);
                CHECK(same_position(lexer.position, before));
                CHECK(diagnostic.span.source_id == 7 &&
                      diagnostic.span.start.offset >= before.offset);
                CHECK(diagnostic.span.start.offset < diagnostic.span.end.offset &&
                      diagnostic.span.end.offset <= length);
                break;
            }
        }
        CHECK(step <= length);
        free(source);
    }
}

static const struct
{
    const char *name;
    void (*run)(void);
} span_cases[] = {
    {"source_identity", check_source_identity},
    {"multiline_span", check_multiline_span},
    {"invalid_byte_matrix", check_invalid_byte_matrix},
    {"diagnostic_preservation", check_diagnostic_preservation},
    {"scanner_overflow", check_scanner_overflow},
    {"bounded_inputs", check_bounded_inputs},
    {"escape_decoder", check_escape_decoder},
    {"literal_bytes", check_literal_bytes},
    {"literal_sequences", check_literal_sequences},
    {"long_literals", check_long_literals},
};

/* The same tables drive discovery and execution, including individual selection. */
int main(int argc, char **argv)
{
    static const struct
    {
        const char *prefix;
        const Case *cases;
        size_t count;
        enum Operation operation;
    } groups[] = {
        {"peek", peek_cases, COUNT(peek_cases), PEEK},
        {"advance", advance_cases, COUNT(advance_cases), ADVANCE},
        {"match", match_cases, COUNT(match_cases), MATCH},
        {"peek_n_ahead", peek_n_ahead_cases, COUNT(peek_n_ahead_cases), LOOKAHEAD},
        {"skip_whitespace", skip_whitespace_cases, COUNT(skip_whitespace_cases), SKIP_WHITESPACE},
    };
    size_t group, index;
    int list = argc == 2 && strcmp(argv[1], "--list") == 0;
    if (argc > 2)
        goto usage;
    for (group = 0; group < COUNT(groups); ++group)
    {
        for (index = 0; index < groups[group].count; ++index)
        {
            const Case *test = &groups[group].cases[index];
            char name[128];
            int length =
                snprintf(name, sizeof name, "lexer.%s_%s", groups[group].prefix, test->name);
            if (length < 0 || (size_t)length >= sizeof name)
                return EXIT_FAILURE;
            if (list)
                puts(name);
            else if (argc == 1 || strcmp(argv[1], name) == 0)
            {
                run_case(test, groups[group].operation, name);
                if (argc == 2)
                    return EXIT_SUCCESS;
            }
        }
    }
    for (index = 0; index < COUNT(token_cases); ++index)
    {
        char name[128];
        snprintf(name, sizeof name, "lexer.next_token_%s", token_cases[index].name);
        if (list)
            puts(name);
        else if (argc == 1 || strcmp(argv[1], name) == 0)
        {
            run_token_case(index, name);
            if (argc == 2)
                return EXIT_SUCCESS;
        }
    }
    for (index = 0; index < COUNT(token_sequences); ++index)
    {
        char name[128];
        int length =
            snprintf(name, sizeof name, "lexer.next_token_%s", token_sequences[index].name);
        if (length < 0 || (size_t)length >= sizeof name)
            return EXIT_FAILURE;
        if (list)
            puts(name);
        else if (argc == 1 || strcmp(argv[1], name) == 0)
        {
            run_token_sequence(index, name);
            if (argc == 2)
                return EXIT_SUCCESS;
        }
    }
    for (index = 0; index < COUNT(span_cases); ++index)
    {
        char name[128];
        snprintf(name, sizeof name, "lexer.next_token_%s", span_cases[index].name);
        if (list)
            puts(name);
        else if (argc == 1 || strcmp(argv[1], name) == 0)
        {
            span_cases[index].run();
            printf("%s passed\n", name);
            if (argc == 2)
                return EXIT_SUCCESS;
        }
    }
    for (index = 0; index < COUNT(failure_cases); ++index)
    {
        char name[128];
        snprintf(name, sizeof name, "lexer.next_token_error_%s", failure_cases[index].name);
        if (list)
            puts(name);
        else if (argc == 1 || strcmp(argv[1], name) == 0)
        {
            run_failure_case(index, name);
            if (argc == 2)
                return EXIT_SUCCESS;
        }
    }
    if (argc == 1 || list)
        return EXIT_SUCCESS;
usage:
    fprintf(stderr, "Usage: %s [test-name|--list]\n", argv[0]);
    return EXIT_FAILURE;
}
