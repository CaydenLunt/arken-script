#include "../../compiler/frontend/lexer/lexer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define MAX_POSITION ((size_t)-1)
static const unsigned char bytes[] = {'a', 0, 0xFF};

typedef struct {
    unsigned char byte;
    int result;
    size_t position;
} Step;

typedef struct {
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
    {"multiple", "abc", 3, 0, 0, 0, 5, {{0, 'a', 1}, {0, 'b', 2}, {0, 'c', 3}, {0, EOF, 3}, {0, EOF, 3}}},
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
    {"multiple", "ab", 2, 0, 0, 0, 5, {{'x', 0, 0}, {'a', 1, 1}, {'b', 1, 2}, {0, EOF, 2}, {0, EOF, 2}}},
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

enum Operation { PEEK, ADVANCE, MATCH, LOOKAHEAD, SKIP_WHITESPACE };

static void run_case(const Case *test, enum Operation operation, const char *name)
{
    /* Arrange */
    size_t position = test->position;
    size_t step;
    for (step = 0; step < test->step_count; ++step) {
        const Step *expected = &test->steps[step];
        size_t *argument = test->null_position ? NULL : &position;
        int result;
        /* Act */
        switch (operation) {
        case PEEK: result = lexer_peek(test->source, test->length, position); break;
        case ADVANCE: result = lexer_advance(test->source, test->length, argument); break;
        case MATCH: result = lexer_match(test->source, test->length, argument, expected->byte); break;
        case SKIP_WHITESPACE:
            result = lexer_skip_whitespace(test->source, test->length, argument);
            break;
        case LOOKAHEAD:
            result = lexer_peek_n_ahead(test->source, test->length, position, test->distance);
            break;
        default: exit(EXIT_FAILURE);
        }
        /* Assert */
        if (result != expected->result || position != expected->position) {
            fprintf(stderr, "%s step %zu: expected result %d, position %zu; got %d, %zu\n",
                    name, step + 1, expected->result, expected->position, result, position);
            exit(EXIT_FAILURE);
        }
    }
    printf("%s passed\n", name);
}

static const struct {
    const char *name;
    const char *source;
    size_t length, position;
    int null_lexer, null_token, result;
    size_t final_position, start, token_length;
    size_t line, column, final_line, final_column, token_line, token_column;
} token_cases[] = {
    {"byte", "abc", 3, 0, 0, 0, 0, 1, 0, 1, 7, 9, 7, 10, 7, 9},
    {"whitespace", " \t\n\r\f\va", 7, 0, 0, 0, 0, 7, 6, 1, 7, 9, 8, 5, 8, 4},
    {"embedded_zero", (const char *)bytes, 3, 1, 0, 0, 0, 2, 1, 1, 7, 9, 7, 10, 7, 9},
    {"unsigned_byte", (const char *)bytes, 3, 2, 0, 0, 0, 3, 2, 1, 7, 9, 7, 10, 7, 9},
    {"empty", "", 0, 0, 0, 0, EOF, 0, 0, 0, 7, 9, 7, 9, 7, 9},
    {"end", "abc", 3, 3, 0, 0, EOF, 3, 3, 0, 7, 9, 7, 9, 7, 9},
    {"past_end", "abc", 3, MAX_POSITION, 0, 0, LEXER_OUT_OF_BOUNDS,
        MAX_POSITION, 0, 0, 7, 9, 7, 9, 0, 0},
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
    {"column_overflow", "a", 1, 0, 0, 0, LEXER_OUT_OF_BOUNDS,
        0, 0, 0, 1, MAX_POSITION, 1, MAX_POSITION, 0, 0},
    {"line_overflow_after_space", " \n", 2, 0, 0, 0, LEXER_OUT_OF_BOUNDS,
        0, 0, 0, MAX_POSITION, 1, MAX_POSITION, 1, 0, 0},
    {"column_overflow_after_space", " a", 2, 0, 0, 0, LEXER_OUT_OF_BOUNDS,
        0, 0, 0, 1, MAX_POSITION - 1, 1, MAX_POSITION - 1, 0, 0},
    {"single_character", "Z", 1, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1, 2, 1, 1},
    {"whitespace_only", " \t\n\r\f\v", 6, 0, 0, 0, EOF, 6, 6, 0, 1, 1, 2, 4, 2, 4},
    {"newline_handling", "\na", 2, 0, 0, 0, 0, 2, 1, 1, 4, 8, 5, 2, 5, 1},
    {"multiline_whitespace", " \n\t\n  x", 7, 0, 0, 0, 0, 7, 6, 1, 1, 1, 3, 4, 3, 3},
};

typedef struct {
    int result;
    enum token_type type;
    unsigned char value;
    size_t start, length, line, column, position, final_line, final_column;
} TokenStep;

/* No terminator or spare byte is part of this source array. */
static const unsigned char token_buffer[] = {'A', 0, 0x80, 0xFF};
static const struct {
    const char *name, *source;
    size_t length, step_count;
    TokenStep steps[6];
} token_sequences[] = {
    {"multiple_characters", "abc", 3, 5, {
        {0, TOKEN_CHARACTER, 'a', 0, 1, 1, 1, 1, 1, 2},
        {0, TOKEN_CHARACTER, 'b', 1, 1, 1, 2, 2, 1, 3},
        {0, TOKEN_CHARACTER, 'c', 2, 1, 1, 3, 3, 1, 4},
        {EOF, TOKEN_EOF, 0, 3, 0, 1, 4, 3, 1, 4},
        {EOF, TOKEN_EOF, 0, 3, 0, 1, 4, 3, 1, 4},
    }},
    {"intermediate_whitespace", "a \t b\nc", 7, 4, {
        {0, TOKEN_CHARACTER, 'a', 0, 1, 1, 1, 1, 1, 2},
        {0, TOKEN_CHARACTER, 'b', 4, 1, 1, 5, 5, 1, 6},
        {0, TOKEN_CHARACTER, 'c', 6, 1, 2, 1, 7, 2, 2},
        {EOF, TOKEN_EOF, 0, 7, 0, 2, 2, 7, 2, 2},
    }},
    {"trailing_whitespace_sequence", "a \n\t", 4, 3, {
        {0, TOKEN_CHARACTER, 'a', 0, 1, 1, 1, 1, 1, 2},
        {EOF, TOKEN_EOF, 0, 4, 0, 2, 2, 4, 2, 2},
        {EOF, TOKEN_EOF, 0, 4, 0, 2, 2, 4, 2, 2},
    }},
    {"non_null_terminated_source", (const char *)token_buffer, sizeof token_buffer, 6, {
        {0, TOKEN_CHARACTER, 'A', 0, 1, 1, 1, 1, 1, 2},
        {0, TOKEN_CHARACTER, 0, 1, 1, 1, 2, 2, 1, 3},
        {0, TOKEN_CHARACTER, 0x80, 2, 1, 1, 3, 3, 1, 4},
        {0, TOKEN_CHARACTER, 0xFF, 3, 1, 1, 4, 4, 1, 5},
        {EOF, TOKEN_EOF, 0, 4, 0, 1, 5, 4, 1, 5},
        {EOF, TOKEN_EOF, 0, 4, 0, 1, 5, 4, 1, 5},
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
    struct lexer lexer = {token_sequences[index].source, token_sequences[index].length,
                          17, {0, 1, 1}};
    struct token token = {0};
    size_t step;
    for (step = 0; step < token_sequences[index].step_count; ++step) {
        const TokenStep *expected = &token_sequences[index].steps[step];
        struct source_span span = {17,
            {expected->start, expected->line, expected->column},
            {expected->position, expected->final_line, expected->final_column}};
        /* Act */
        int result = lexer_next_token(&lexer, &token);
        /* Assert: endpoints come from independent fixture values. */
        if (result != expected->result || token.type != expected->type ||
            token.value != expected->value || !same_span(token.span, span) ||
            token.span.end.offset - token.span.start.offset != expected->length ||
            !same_position(lexer.position, span.end) || lexer.source_id != 17 ||
            lexer.source != token_sequences[index].source || lexer.length != token_sequences[index].length) {
            fprintf(stderr, "%s step %zu: unexpected status, span or state\n", name, step + 1);
            exit(EXIT_FAILURE);
        }
    }
    printf("%s passed\n", name);
}

static void run_token_case(size_t index, const char *name)
{
    /* Arrange: every sentinel span field differs from emitted coordinates. */
    struct lexer lexer = {token_cases[index].source, token_cases[index].length, 29,
                         {token_cases[index].position,
                          token_cases[index].line, token_cases[index].column}};
    struct token token = {TOKEN_STRING, {UINT32_MAX, {8, 11, 13}, {19, 23, 31}}, 42};
    struct token before = token;
    struct source_position final = {token_cases[index].final_position,
                                   token_cases[index].final_line, token_cases[index].final_column};
    int result;
    /* Act */
    result = lexer_next_token(token_cases[index].null_lexer ? NULL : &lexer,
                              token_cases[index].null_token ? NULL : &token);
    /* Assert */
    if (result != token_cases[index].result || !same_position(lexer.position, final) ||
        lexer.source != token_cases[index].source || lexer.source_id != 29 ||
        lexer.length != token_cases[index].length) goto failure;
    if (result != 0 && result != EOF) {
        if (token.type != before.type || !same_span(token.span, before.span) ||
            token.value != before.value) goto failure;
    } else {
        struct source_span expected = {29,
            {token_cases[index].start, token_cases[index].token_line, token_cases[index].token_column},
            {token_cases[index].final_position, token_cases[index].final_line, token_cases[index].final_column}};
        if (token.type != (result == EOF ? TOKEN_EOF : TOKEN_CHARACTER) ||
            !same_span(token.span, expected) ||
            token.span.end.offset - token.span.start.offset != token_cases[index].token_length ||
            token.value != (result == EOF ? 0 :
                (unsigned char)token_cases[index].source[token_cases[index].start])) goto failure;
        if (result == EOF) {
            before = token;
            if (lexer_next_token(&lexer, &token) != EOF ||
                !same_position(lexer.position, final) || lexer.source_id != 29 ||
                lexer.source != token_cases[index].source || lexer.length != token_cases[index].length ||
                token.type != before.type || !same_span(token.span, before.span) ||
                token.value != 0) goto failure;
        }
    }
    printf("%s passed\n", name);
    return;
failure:
    fprintf(stderr, "%s: unexpected status, state or token fields\n", name);
    exit(EXIT_FAILURE);
}

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "%s:%d: FAIL: %s\n", __FILE__, __LINE__, #condition); \
    exit(EXIT_FAILURE); } } while (0)

static void check_source_identity(void)
{
    /* Arrange: separate caller-owned snapshots, including identical contents. */
    const char first[] = {'x'};
    const char second[] = {'x'};
    struct lexer a = {first, sizeof first, 0, {0, 1, 1}};
    struct lexer b = {second, sizeof second, UINT32_MAX, {0, 1, 1}};
    struct token ta = {0}, tb = {0};
    /* Act */
    int ra = lexer_next_token(&a, &ta);
    int rb = lexer_next_token(&b, &tb);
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
    CHECK(lexer_next_token(&a, &ta) == EOF);
    CHECK(lexer_next_token(&b, &tb) == EOF);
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
    int r1 = lexer_next_token(&lexer, &first);
    int r2 = lexer_next_token(&lexer, &last);
    int r3 = lexer_next_token(&lexer, &eof);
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

static const struct {
    const char *name;
    void (*run)(void);
} span_cases[] = {
    {"source_identity", check_source_identity},
    {"multiline_span", check_multiline_span},
};

/* The same tables drive discovery and execution, including individual selection. */
int main(int argc, char **argv)
{
    static const struct {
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
    if (argc > 2) goto usage;
    for (group = 0; group < COUNT(groups); ++group) {
        for (index = 0; index < groups[group].count; ++index) {
            const Case *test = &groups[group].cases[index];
            char name[128];
            int length = snprintf(name, sizeof name, "lexer.%s_%s", groups[group].prefix, test->name);
            if (length < 0 || (size_t)length >= sizeof name) return EXIT_FAILURE;
            if (list) puts(name);
            else if (argc == 1 || strcmp(argv[1], name) == 0) {
                run_case(test, groups[group].operation, name);
                if (argc == 2) return EXIT_SUCCESS;
            }
        }
    }
    for (index = 0; index < COUNT(token_cases); ++index) {
        char name[128];
        snprintf(name, sizeof name, "lexer.next_token_%s", token_cases[index].name);
        if (list) puts(name);
        else if (argc == 1 || strcmp(argv[1], name) == 0) {
            run_token_case(index, name);
            if (argc == 2) return EXIT_SUCCESS;
        }
    }
    for (index = 0; index < COUNT(token_sequences); ++index) {
        char name[128];
        int length = snprintf(name, sizeof name, "lexer.next_token_%s", token_sequences[index].name);
        if (length < 0 || (size_t)length >= sizeof name) return EXIT_FAILURE;
        if (list) puts(name);
        else if (argc == 1 || strcmp(argv[1], name) == 0) {
            run_token_sequence(index, name);
            if (argc == 2) return EXIT_SUCCESS;
        }
    }
    for (index = 0; index < COUNT(span_cases); ++index) {
        char name[128];
        snprintf(name, sizeof name, "lexer.next_token_%s", span_cases[index].name);
        if (list) puts(name);
        else if (argc == 1 || strcmp(argv[1], name) == 0) {
            span_cases[index].run();
            printf("%s passed\n", name);
            if (argc == 2) return EXIT_SUCCESS;
        }
    }
    if (argc == 1 || list) return EXIT_SUCCESS;
usage:
    fprintf(stderr, "Usage: %s [test-name|--list]\n", argv[0]);
    return EXIT_FAILURE;
}
