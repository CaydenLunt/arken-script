#include "lexer.h"
#include "../../compiler/frontend/lexer/lexer.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Check that lexer_peek returns the correct character for a valid position.
 */
void test_lexer_peek_valid_position(void)
{
    /* Arrange */
    const char *source = "Hello, World!";
    size_t length = 13;
    size_t position = 7;

    /* Act */
    int result = lexer_peek(source, length, position);

    /* Assert */
    if (result != 'W')
    {
        printf("%s failed: expected %d, got %d\n", __func__, 'W', result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("%s passed\n", __func__);
    }
}

/*
 * Check that lexer_peek returns the correct character for the last byte.
 */
void test_lexer_peek_last_byte(void)
{
    /* Arrange */
    const char *source = "Hello, World!";
    size_t length = 13;
    size_t position = 12;

    /* Act */
    int result = lexer_peek(source, length, position);

    /* Assert */
    if (result != '!')
    {
        printf("%s failed: expected %d, got %d\n", __func__, '!', result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("%s passed\n", __func__);
    }
}

/*
 * Check that lexer_peek returns EOF at the end of the source.
 */
void test_lexer_peek_end_of_source(void)
{
    /* Arrange */
    const char *source = "abc";
    size_t length = 3;
    size_t position = length;

    /* Act */
    int result = lexer_peek(source, length, position);

    /* Assert */
    if (result != EOF)
    {
        printf("%s failed: expected %d, got %d\n",
               __func__, EOF, result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("%s passed\n", __func__);
    }
}

/*
 * Check that lexer_peek returns EOF for a position beyond the source.
 */
void test_lexer_peek_out_of_bounds(void)
{
    /* Arrange */
    const char *source = "abc";
    size_t length = 3;
    size_t position = (size_t)-1;

    /* Act */
    int result = lexer_peek(source, length, position);

    /* Assert */
    if (result != EOF)
    {
        printf("%s failed: expected %d, got %d\n",
               __func__, EOF, result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("%s passed\n", __func__);
    }
}

/*
 * Check that lexer_peek returns EOF for an empty source.
 */
void test_lexer_peek_empty_source(void)
{
    /* Arrange */
    const char *source = "";
    size_t length = 0;
    size_t position = 0;

    /* Act */
    int result = lexer_peek(source, length, position);

    /* Assert */
    if (result != EOF)
    {
        printf("%s failed: expected %d, got %d\n",
               __func__, EOF, result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("%s passed\n", __func__);
    }
}

/*
 * Check that lexer_peek returns LEXER_INVALID_SOURCE for a null source.
 */
void test_lexer_peek_null_source(void)
{
    /* Arrange */
    const char *source = NULL;
    size_t length = 1;
    size_t position = 0;

    /* Act */
    int result = lexer_peek(source, length, position);

    /* Assert */
    if (result != LEXER_INVALID_SOURCE)
    {
        printf("%s failed: expected %d, got %d\n",
               __func__, LEXER_INVALID_SOURCE, result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("%s passed\n", __func__);
    }
}

/*
 * Check that lexer_peek returns an unsigned byte without confusing it with EOF.
 */
void test_lexer_peek_unsigned_byte(void)
{
    /* Arrange */
    const unsigned char bytes[] = {0xFF};
    const char *source = (const char *)bytes;
    size_t length = sizeof bytes;
    size_t position = 0;

    /* Act */
    int result = lexer_peek(source, length, position);

    /* Assert */
    if (result != 255)
    {
        printf("%s failed: expected %d, got %d\n",
               __func__, 255, result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("%s passed\n", __func__);
    }
}

/*
 * Check that lexer_advance returns the correct character for a valid position
 * and advances the position.
 */
void test_lexer_advance_valid_position(void)
{
    /* Arrange */
    const char *source = "Hello, World!";
    size_t length = strlen(source);
    size_t position = 0;

    /* Act */
    int result = lexer_advance(source, length, &position);

    /* Assert */
    if (result != 'H' || position != 1)
    {
        printf("%s failed: expected %d and position 1, got %d and position %zu\n", __func__, 'H', result, position);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("%s passed\n", __func__);
    }
}

/*
 * Check that lexer_advance returns the correct character for the last byte
 * and advances the position to the end.
 */
void test_lexer_advance_last_byte(void)
{
    const char *source = "Hello, World!";
    size_t length = strlen(source);
    size_t position = length - 1;

    int result = lexer_advance(source, length, &position);

    if (result != '!' || position != length)
    {
        printf("%s failed: expected %d and position %zu, got %d and position %zu\n", __func__, '!', length, result, position);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("%s passed\n", __func__);
    }
}

/*
 * Check that lexer_advance returns EOF for a position at the end of the source
 * and does not advance the position.
 */
void test_lexer_advance_out_of_bounds(void)
{
    const char *source = "abc";
    size_t length = strlen(source);
    size_t position = length;

    int result = lexer_advance(source, length, &position);

    if (result != EOF || position != length)
    {
        printf("%s failed: expected %d and position %zu, got %d and position %zu\n", __func__, EOF, length, result, position);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("%s passed\n", __func__);
    }
}

/*
 * Check that lexer_advance returns LEXER_INVALID_ARGUMENT for a null position and does not advance.
 */
void test_lexer_advance_null_position(void)
{
    const char *source = "abc";
    size_t length = strlen(source);
    size_t *position = NULL;

    int result = lexer_advance(source, length, position);

    if (result != LEXER_INVALID_ARGUMENT ||
        lexer_advance(NULL, 0, NULL) != LEXER_INVALID_SOURCE ||
        lexer_advance(source, 0, NULL) != LEXER_INVALID_ARGUMENT)
    {
        printf("%s failed: expected %d, got %d\n", __func__, LEXER_INVALID_ARGUMENT, result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("%s passed\n", __func__);
    }
}

/*
 * Check that lexer_advance returns LEXER_INVALID_SOURCE for a null source and does not advance.
 */
void test_lexer_advance_null_source(void)
{
    const char *source = NULL;
    size_t length = 1;
    size_t position = 0;

    int result = lexer_advance(source, length, &position);

    if (result != LEXER_INVALID_SOURCE || position != 0)
    {
        printf("%s failed: expected %d and position 0, got %d and position %zu\n", __func__, LEXER_INVALID_SOURCE, result, position);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("%s passed\n", __func__);
    }
}

/*
 * Check that lexer_advance returns EOF at the end without changing the position.
 */
void test_lexer_advance_end_of_source(void)
{
    const char *source = "abc";
    size_t length = strlen(source);
    size_t position = length;

    int result = lexer_advance(source, length, &position);

    if (result != EOF || position != length)
    {
        printf("%s failed: expected %d and position %zu, got %d and position %zu\n", __func__, EOF, length, result, position);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("%s passed\n", __func__);
    }
}

/*
 * Check that successive lexer_advance calls return each byte and reach the end.
 */
void test_lexer_advance_multiple(void)
{
    const char *source = "abc";
    size_t length = strlen(source);
    size_t position = 0;

    int result1 = lexer_advance(source, length, &position);
    int result2 = lexer_advance(source, length, &position);
    int result3 = lexer_advance(source, length, &position);

    if (result1 != 'a' || result2 != 'b' || result3 != 'c' || position != length)
    {
        printf("%s failed: expected 'a', 'b', 'c' and position %zu, got %d, %d, %d and position %zu\n", __func__, length, result1, result2, result3, position);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("%s passed\n", __func__);
    }
}

static void test_lexer_peek_n_ahead_boundaries(void)
{
    /* Arrange: explicit lengths exclude string terminators. */
    static const unsigned char bytes[] = {'a', 0, 0xFF};
    static const struct
    {
        const char *name;
        const char *source;
        size_t length;
        size_t position;
        size_t n;
        int expected;
    } cases[] = {
        {"zero distance", "abcd", 4, 1, 0, 'b'},
        {"one ahead", "abcd", 4, 1, 1, 'c'},
        {"multiple ahead", "abcd", 4, 1, 2, 'd'},
        {"exact end", "abcd", 4, 1, 3, LEXER_OUT_OF_BOUNDS},
        {"past end", "abcd", 4, 1, 4, LEXER_OUT_OF_BOUNDS},
        {"last byte", "abcd", 4, 3, 0, 'd'},
        {"past last byte", "abcd", 4, 3, 1, LEXER_OUT_OF_BOUNDS},
        {"position at end", "abcd", 4, 4, 0, EOF},
        {"position past end", "abcd", 4, 5, 0, EOF},
        {"empty", "", 0, 0, 0, EOF},
        {"null source", NULL, 1, 0, 0, LEXER_INVALID_SOURCE},
        {"null before EOF", NULL, 0, 0, (size_t)-1, LEXER_INVALID_SOURCE},
        {"EOF before lookahead", "abcd", 4, 4, (size_t)-1, EOF},
        {"overflowing distance", "abcd", 4, 1, (size_t)-1, LEXER_OUT_OF_BOUNDS},
        {"maximum position", "abcd", 4, (size_t)-1, 2, EOF},
        {"embedded zero", (const char *)bytes, sizeof bytes, 0, 1, 0},
        {"unsigned byte", (const char *)bytes, sizeof bytes, 0, 2, 255},
    };
    size_t index;

    for (index = 0; index < sizeof cases / sizeof cases[0]; ++index)
    {
        /* Act */
        int result = lexer_peek_n_ahead(cases[index].source, cases[index].length,
                                      cases[index].position, cases[index].n);

        /* Assert */
        if (result != cases[index].expected)
        {
            printf("%s failed (%s): expected %d, got %d\n", __func__,
                   cases[index].name, cases[index].expected, result);
            exit(EXIT_FAILURE);
        }
        if (cases[index].n == 0)
        {
            /* Arrange / Act: the same fixture applies to all current-byte reads. */
            size_t position = cases[index].position;
            int peek_result = lexer_peek(cases[index].source, cases[index].length, position);
            int advance_result = lexer_advance(cases[index].source, cases[index].length, &position);
            size_t expected_position = cases[index].position + (cases[index].expected >= 0);

            /* Assert: match the contract and preserve position on failure. */
            if (peek_result != cases[index].expected ||
                advance_result != cases[index].expected || position != expected_position)
            {
                printf("%s failed shared contract (%s)\n", __func__, cases[index].name);
                exit(EXIT_FAILURE);
            }
        }
    }
    printf("%s passed (17 scenarios)\n", __func__);
}

/*
 * List or run individual cases so the runner reports each test separately.
 */
int main(int argc, char **argv)
{
    static const struct
    {
        const char *name;
        void (*run)(void);
    } cases[] = {
        {"lexer.peek_valid_position", test_lexer_peek_valid_position},
        {"lexer.peek_last_byte", test_lexer_peek_last_byte},
        {"lexer.peek_end_of_source", test_lexer_peek_end_of_source},
        {"lexer.peek_out_of_bounds", test_lexer_peek_out_of_bounds},
        {"lexer.peek_empty_source", test_lexer_peek_empty_source},
        {"lexer.peek_null_source", test_lexer_peek_null_source},
        {"lexer.peek_unsigned_byte", test_lexer_peek_unsigned_byte},
        {"lexer.advance_valid_position", test_lexer_advance_valid_position},
        {"lexer.advance_last_byte", test_lexer_advance_last_byte},
        {"lexer.advance_out_of_bounds", test_lexer_advance_out_of_bounds},
        {"lexer.advance_null_position", test_lexer_advance_null_position},
        {"lexer.advance_null_source", test_lexer_advance_null_source},
        {"lexer.advance_end_of_source", test_lexer_advance_end_of_source},
        {"lexer.advance_multiple", test_lexer_advance_multiple},
        {"lexer.peek_n_ahead_boundaries", test_lexer_peek_n_ahead_boundaries},
    };
    size_t index;

    for (index = 0; index < sizeof cases / sizeof cases[0]; ++index)
    {
        if (argc == 1)
        {
            cases[index].run();
        }
        else if (argc == 2)
        {
            if (strcmp(argv[1], "--list") == 0)
            {
                puts(cases[index].name);
            }
            else if (strcmp(argv[1], cases[index].name) == 0)
            {
                cases[index].run();
                return EXIT_SUCCESS;
            }
        }
    }
    if (argc == 1 || (argc == 2 && strcmp(argv[1], "--list") == 0))
    {
        return EXIT_SUCCESS;
    }
    fprintf(stderr, "Usage: %s [test-name|--list]\n", argv[0]);
    return EXIT_FAILURE;
}
