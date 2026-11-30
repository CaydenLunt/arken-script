#include "lexer.h"
#include <stddef.h>
#include <stdio.h>

int lexer_peek(const char *source, size_t length, size_t position)
{
    if (source == NULL || position >= length) {
        return EOF;
    }

    return (unsigned char)source[position];
}