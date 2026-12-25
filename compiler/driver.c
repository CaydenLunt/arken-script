#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "frontend/parser/parser.h"
#include "frontend/resolver.h"
#include "frontend/semantic.h"
#include "ir/ir.h"
#include "backend/c11.h"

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

struct options
{
    bool parse, resolve, check, dump_ir, emit_c;
    enum shadow_mode shadow;
};
struct diagnostics
{
    char *const *paths;
    enum shadow_mode shadow;
};

static void name_event(void *context, enum resolve_event event, struct source_span use,
                       struct source_span related)
{
    struct diagnostics *d = context;
    const char *message;
    const char *severity = "error";
    const char *note = "previous declaration";
    switch (event)
    {
    case RESOLVED_NAME:
        return;
    case RESOLVE_SHADOW:
        message = "declaration shadows an outer name [-Wshadow]";
        if (d->shadow == SHADOW_WARN)
            severity = "warning";
        break;
    case RESOLVE_DUPLICATE:
        message = "duplicate name";
        break;
    case RESOLVE_UNKNOWN:
        message = "unknown name";
        note = "enclosing function";
        break;
    default:
        message = "name resolution failed";
        note = "related location";
        break;
    }
    fprintf(stderr, "%s:%zu:%zu: %s: %s\n", d->paths[use.source_id], use.start.line,
            use.start.column, severity, message);
    fprintf(stderr, "%s:%zu:%zu: note: %s\n", d->paths[related.source_id], related.start.line,
            related.start.column, note);
}

static bool check_syntax(char *const paths[], struct lexer lexer, struct options options)
{
    struct parser p = {0};
    p.lexer = lexer;
    struct ast tree = {0};
    ast_id root = AST_INVALID_ID;
    enum parser_status status = parser_advance(&p);
    if (status == PARSER_SUCCESS)
        status = parser_parse_source(&p, &tree, &root);
    if (status == PARSER_SUCCESS && options.resolve)
    {
        struct resolve_module file = {.name = "Main",
                                      .site = ast_get(&tree, root)->span,
                                      .bytes = lexer.source,
                                      .tree = &tree,
                                      .root = root};
        struct diagnostics diagnostics = {paths, options.shadow};
        if (options.check)
        {
            struct semantic_error error;
            bool ok;
            if (options.dump_ir || options.emit_c)
            {
                struct ir_module module = {0};
                ok = ir_lower(&module, &file, NULL, options.shadow, name_event, &diagnostics,
                              &error);
                if (ok)
                {
                    ok = options.emit_c ? emit_c11(&module, stdout, &error)
                                        : ir_dump(&module, stdout);
                    ok = ok && fflush(stdout) == 0;
                    if (!ok && !error.message)
                        report(paths, lexer.source_id, NULL,
                               options.emit_c ? "cannot write C" : "cannot write IR");
                }
                ir_dispose(&module);
            }
            else
                ok = check_semantics(&file, NULL, options.shadow, name_event, &diagnostics, &error);
            if (!ok && error.message)
                report(paths, lexer.source_id, &error.site.start, error.message);
            ast_dispose(&tree);
            return ok;
        }
        enum resolve_status result =
            resolve_names(&file, 1, options.shadow, name_event, &diagnostics);
        ast_dispose(&tree);
        if (result == RESOLVE_NO_MEMORY || result == RESOLVE_INVALID_INPUT)
            report(paths, lexer.source_id, NULL, "resolver failure");
        return result == RESOLVE_OK;
    }
    ast_dispose(&tree);
    const char *message;
    switch (status)
    {
    case PARSER_SUCCESS:
        return true;
    case PARSER_LEXICAL_ERROR:
        message = lexer_message(p.lexer_diagnostic.kind);
        break;
    case PARSER_SYNTAX_ERROR:
        message =
            p.current_token.type == TOKEN_EOF ? "unexpected end of source" : "unexpected token";
        break;
    case PARSER_NESTING_ERROR:
        message = "parser nesting limit exceeded";
        break;
    default:
        report(paths, lexer.source_id, NULL,
               status == PARSER_ALLOCATION_ERROR ? "out of memory parsing source"
                                                 : "parser failure");
        return false;
    }
    report(paths, p.error_span.source_id, &p.error_span.start, message);
    return false;
}

static bool check_source(char *const paths[], uint32_t id, struct options options)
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
    if (options.parse || options.resolve)
    {
        bool ok = check_syntax(paths, lexer, options);
        free(bytes);
        return ok;
    }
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
    struct options options = {0};
    int first = 1;
    for (; first < argc; first++)
    {
        const char *arg = argv[first];
        if (!strcmp(arg, "--"))
        {
            first++;
            break;
        }
        if (!strcmp(arg, "--parse"))
            options.parse = true;
        else if (!strcmp(arg, "--resolve"))
            options.resolve = true;
        else if (!strcmp(arg, "--check"))
            options.resolve = options.check = true;
        else if (!strcmp(arg, "--dump-ir"))
            options.resolve = options.check = options.dump_ir = true;
        else if (!strcmp(arg, "--emit-c"))
            options.resolve = options.check = options.emit_c = true;
        else if (!strcmp(arg, "-Wshadow") || !strcmp(arg, "-Werror=shadow"))
        {
            options.resolve = true;
            if (!strcmp(arg, "-Werror=shadow"))
                options.shadow = SHADOW_ERROR;
            else if (options.shadow == SHADOW_OFF)
                options.shadow = SHADOW_WARN;
        }
        else
            break;
    }
    if (argc <= first || (options.emit_c && (options.dump_ir || argc - first != 1)))
    {
        fprintf(stderr, "usage: arken [--parse|--resolve|--check|--dump-ir|--emit-c] "
                        "[-Wshadow|-Werror=shadow] SOURCE...\n");
        return EXIT_FAILURE;
    }
    int result = EXIT_SUCCESS;
    for (int i = first; i < argc; ++i)
    {
        if (!check_source(argv + first, (uint32_t)(i - first), options))
            result = EXIT_FAILURE;
    }
    return result;
}
