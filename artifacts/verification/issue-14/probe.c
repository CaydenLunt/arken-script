#include "../../../compiler/frontend/lexer/lexer.h"
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    const char source[] = {'a', 'b', 'c'};
    const size_t initial_positions[] = {3, 4, (size_t)-1};
    const char *names[] = {"exact end", "strictly beyond end", "maximum offset"};
    size_t i;
    for (i = 0; i < sizeof initial_positions / sizeof initial_positions[0]; ++i)
    {
        size_t position = initial_positions[i];
        int result = lexer_advance(source, sizeof source, &position);
        printf("%s: length=%zu initial=%zu result=%d expected EOF=%d final=%zu\n", names[i],
               sizeof source, initial_positions[i], result, EOF, position);
        if (result != EOF || position != initial_positions[i])
        {
            puts("FAIL");
            return EXIT_FAILURE;
        }
    }
    puts("PASS: all three independent boundary cases return EOF without mutation");
    return EXIT_SUCCESS;
}
