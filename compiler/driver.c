#include <stdio.h>
#include <stdlib.h>
#include "frontend/lexer/lexer.h"

/* IDs index the invocation's borrowed path list. A NULL position denotes
 * a file-level failure, even when the stream has already yielded bytes. */
static void report(char *const paths[], uint32_t id, const struct source_position *position,
                   const char *message)
{
    fprintf(stderr, "%s", paths[id]);
    if (position)
        fprintf(stderr, ":%zu:%zu", position->line, position->column);
    fprintf(stderr, ": error: %s\n", message);
}

static const char *lexer_message(enum lexer_error_kind kind)
{
    switch (kind)
    {
    case LEXER_ERROR_INVALID_BYTE:
        return "invalid source byte";
    case LEXER_ERROR_UNSUPPORTED_CHARACTER:
        return "unsupported character";
    case LEXER_ERROR_UNTERMINATED_COMMENT:
        return "unterminated block comment";
    case LEXER_ERROR_FORBIDDEN_OPERATOR:
        return "forbidden operator";
    case LEXER_ERROR_MALFORMED_NUMBER:
        return "malformed number";
    case LEXER_ERROR_UNSUPPORTED_LITERAL:
        return "unsupported literal";
    case LEXER_ERROR_UNKNOWN_ESCAPE:
        return "unknown escape";
    case LEXER_ERROR_DANGLING_ESCAPE:
        return "dangling escape";
    case LEXER_ERROR_LITERAL_CONTROL:
        return "control byte in literal";
    case LEXER_ERROR_UNTERMINATED_LITERAL:
        return "unterminated literal";
    case LEXER_ERROR_CHARACTER_LENGTH:
        return "expected one character";
    }
    return "lexical error";
}

/* Caller frees the returned snapshot. Empty input still needs a non-null buffer. */
static char *read_source(FILE *file, size_t *length, const char **error)
{
    size_t capacity = 4096;
    char *bytes = malloc(capacity);
    *length = 0;
    *error = "out of memory reading source";
    if (!bytes)
        return NULL;

    for (;;)
    {
        size_t available = capacity - *length;
        size_t count = fread(bytes + *length, 1, available, file);
        *length += count;
        if (count < available)
        {
            if (!ferror(file) && feof(file))
                return bytes;
            *error = "cannot read source";
            break;
        }
        if (capacity > SIZE_MAX / 2)
        {
            *error = "source too large";
            break;
        }
        capacity *= 2;
        char *grown = realloc(bytes, capacity);
        if (!grown)
            break;
        bytes = grown;
    }
    free(bytes);
    return NULL;
}

static bool check_source(char *const paths[], uint32_t id)
{
    FILE *file = fopen(paths[id], "rb");
    if (!file)
    {
        report(paths, id, NULL, "cannot open source");
        return false;
    }
    size_t length;
    const char *error;
    char *bytes = read_source(file, &length, &error);
    int closed = fclose(file);
    if (!bytes || closed != 0)
    {
        report(paths, id, NULL, bytes ? "cannot close source" : error);
        free(bytes);
        return false;
    }

    struct lexer lexer = {bytes, length, id, {0, 1, 1}};
    struct token token;
    struct lexer_diagnostic diagnostic;
    int status;
    do
    {
        status = lexer_next_token(&lexer, &token, &diagnostic);
    } while (status == 0);

    if (status == LEXER_LEXICAL_ERROR || status == LEXER_UNSUPPORTED)
        report(paths, diagnostic.span.source_id, &diagnostic.span.start,
               lexer_message(diagnostic.kind));
    else if (status != EOF)
        report(paths, id, NULL, "lexer failure");
    free(bytes);
    return status == EOF;
}

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: arken SOURCE...\n");
        return EXIT_FAILURE;
    }
    int result = EXIT_SUCCESS;
    for (int i = 1; i < argc; ++i)
    {
        if (!check_source(argv + 1, (uint32_t)(i - 1)))
            result = EXIT_FAILURE;
    }
    return result;
}
