#define _GNU_SOURCE
#include "../../compiler/frontend/validator/validator.h"
#include <stdlib.h>
#include <string.h>

bool reference_functions(FILE *, ValidatorDiagnostic *);
bool reference_delimiters(FILE *, ValidatorDiagnostic *);

typedef bool (*Validate)(FILE *, ValidatorDiagnostic *);

static size_t compare(const char *name, Validate reference, Validate current)
{
    /* Reproduce the glibc review corpus, including the terminating NUL as input. */
    static const char alphabet[] = "a(){}*/\n\r\t\\\"'[];:!+-=0, ";
    size_t differences = 0;
    for (size_t i = 0; i < 100000; ++i)
    {
        /* Arrange */
        char bytes[30];
        size_t length = 1 + rand() % sizeof bytes;
        for (size_t j = 0; j < length; ++j)
            bytes[j] = alphabet[rand() % sizeof alphabet];
        FILE *source = fmemopen(bytes, length, "r");
        if (!source)
        {
            perror("fmemopen");
            exit(EXIT_FAILURE);
        }

        /* Act */
        ValidatorDiagnostic before = {0}, after = {0};
        bool expected = reference(source, &before);
        rewind(source);
        bool actual = current(source, &after);
        if (fclose(source))
        {
            perror("fclose");
            exit(EXIT_FAILURE);
        }

        /* Assert */
        bool same_message = before.message && after.message
                                ? strcmp(before.message, after.message) == 0
                                : before.message == after.message;
        if (expected == actual && before.line == after.line && before.column == after.column &&
            same_message)
            continue;
        if (++differences > 3)
            continue;
        fprintf(stderr, "%s case %zu input (hex):", name, i);
        for (size_t j = 0; j < length; ++j)
            fprintf(stderr, " %02x", (unsigned char)bytes[j]);
        fprintf(stderr, "\n  reference %d %zu:%zu %s\n  current   %d %zu:%zu %s\n", expected,
                before.line, before.column, before.message ? before.message : "(none)", actual,
                after.line, after.column, after.message ? after.message : "(none)");
    }
    printf("%s: %zu differences in 100000 inputs\n", name, differences);
    return differences;
}

int main(void)
{
    srand(20);
    size_t differences = compare("functions", reference_functions, validator_validate);
    differences += compare("delimiters", reference_delimiters, validator_validate_delimiters);
    return differences ? EXIT_FAILURE : EXIT_SUCCESS;
}
