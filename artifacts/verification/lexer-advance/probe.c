#include "../../../compiler/frontend/lexer/lexer.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    const unsigned char source[] = {'a', 0, 0xFF};
    const int expected_results[] = {0, 255, EOF, EOF};
    const size_t expected_positions[] = {2, 3, 3, 3};
    size_t position = 1;
    size_t i;
    printf("CHAR_BIT=%d; explicit buffer length=%zu; initial position=%zu\n", CHAR_BIT,
           sizeof source, position);
    if (CHAR_BIT != 8)
    {
        puts("UNSUPPORTED: this evidence probe requires 8-bit bytes");
        return EXIT_FAILURE;
    }
    for (i = 0; i < sizeof expected_results / sizeof expected_results[0]; ++i)
    {
        int result = lexer_advance((const char *)source, sizeof source, &position);
        printf("step %zu: result=%d expected=%d position=%zu expected=%zu\n", i + 1, result,
               expected_results[i], position, expected_positions[i]);
        if (result != expected_results[i] || position != expected_positions[i])
        {
            puts("FAIL");
            return EXIT_FAILURE;
        }
    }
    puts("PASS: embedded NUL -> 0xFF -> EOF -> repeated EOF");
    return EXIT_SUCCESS;
}
