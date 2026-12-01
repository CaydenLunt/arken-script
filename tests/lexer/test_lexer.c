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
 * Check that lexer_peek returns EOF for a null source.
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
 * Check that lexer_advance returns EOF for a null position and does not advance.
 */
void test_lexer_advance_null_position(void)
{
    const char *source = "abc";
    size_t length = strlen(source);
    size_t *position = NULL;

    int result = lexer_advance(source, length, position);

    if (result != EOF)
    {
        printf("%s failed: expected %d, got %d\n", __func__, EOF, result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("%s passed\n", __func__);
    }
}

/*
 * Check that lexer_advance returns EOF for a null source and does not advance.
 */
void test_lexer_advance_null_source(void)
{
    const char *source = NULL;
    size_t length = 1;
    size_t position = 0;

    int result = lexer_advance(source, length, &position);

    if (result != EOF || position != 0)
    {
        printf("%s failed: expected %d and position 0, got %d and position %zu\n", __func__, EOF, result, position);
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
