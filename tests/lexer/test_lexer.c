#include "lexer.h"
#include "../../compiler/frontend/lexer/lexer.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Check that lexer_peek returns the
 *  correct character for a valid position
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
        printf("test_lexer_peek_valid_position failed: expected %d, got %d\n", 'W', result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("test_lexer_peek_valid_position passed\n");
    }
}

/*
 * Check that lexer_peek returns the 
 * correct character for the last byte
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
        printf("test_lexer_peek_last_byte failed: expected %d, got %d\n", '!', result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("test_lexer_peek_last_byte passed\n");
    }
}

/*
 * Check that lexer_peek returns EOF
 * at the end of the source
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
        printf("test_lexer_peek_end_of_source failed: expected %d, got %d\n",
               EOF, result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("test_lexer_peek_end_of_source passed\n");
    }
}

/*
 * Check that lexer_peek returns EOF
 * for a position beyond the source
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
        printf("test_lexer_peek_out_of_bounds failed: expected %d, got %d\n",
               EOF, result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("test_lexer_peek_out_of_bounds passed\n");
    }
}

/*
 * Check that lexer_peek returns EOF
 * for an empty source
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
        printf("test_lexer_peek_empty_source failed: expected %d, got %d\n",
               EOF, result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("test_lexer_peek_empty_source passed\n");
    }
}

/*
 * Check that lexer_peek returns EOF
 * for a null source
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
        printf("test_lexer_peek_null_source failed: expected %d, got %d\n",
               EOF, result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("test_lexer_peek_null_source passed\n");
    }
}

/*
 * Check that lexer_peek returns an unsigned
 * byte value without confusing it with EOF
 */
void test_lexer_peek_unsigned_byte(void)
{
    /* Arrange */
    const unsigned char bytes[] = { 0xFF };
    const char *source = (const char *)bytes;
    size_t length = sizeof bytes;
    size_t position = 0;

    /* Act */
    int result = lexer_peek(source, length, position);

    /* Assert */
    if (result != 255)
    {
        printf("test_lexer_peek_unsigned_byte failed: expected %d, got %d\n",
               255, result);
        exit(EXIT_FAILURE);
    }
    else
    {
        printf("test_lexer_peek_unsigned_byte passed\n");
    }
}

/* List or run individual cases so the runner reports each test separately. */
int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        void (*run)(void);
    } cases[] = {
        {"lexer.peek_valid_position", test_lexer_peek_valid_position},
        {"lexer.peek_last_byte", test_lexer_peek_last_byte},
        {"lexer.peek_end_of_source", test_lexer_peek_end_of_source},
        {"lexer.peek_out_of_bounds", test_lexer_peek_out_of_bounds},
        {"lexer.peek_empty_source", test_lexer_peek_empty_source},
        {"lexer.peek_null_source", test_lexer_peek_null_source},
        {"lexer.peek_unsigned_byte", test_lexer_peek_unsigned_byte}
    };
    size_t index;

    for (index = 0; index < sizeof cases / sizeof cases[0]; ++index) {
        if (argc == 1) {
            cases[index].run();
        } else if (argc == 2) {
            if (strcmp(argv[1], "--list") == 0) {
                puts(cases[index].name);
            } else if (strcmp(argv[1], cases[index].name) == 0) {
                cases[index].run();
                return EXIT_SUCCESS;
            }
        }
    }
    if (argc == 1 || (argc == 2 && strcmp(argv[1], "--list") == 0)) {
        return EXIT_SUCCESS;
    }
    fprintf(stderr, "Usage: %s [test-name|--list]\n", argv[0]);
    return EXIT_FAILURE;
}
