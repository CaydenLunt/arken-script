#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "frontend/parser/parser.h"
#include "frontend/resolver.h"
#include "frontend/semantic.h"
#include "ir/ir.h"
#include "backend/c11.h"

/* One output mode per driver invocation. */
static bool json_diagnostics;

static void json_string(const char *text)
{
    fputc('"', stderr);
    for (const unsigned char *s = (const unsigned char *)text; *s; ++s)
    {
        if (*s == '"' || *s == '\\')
            fputc('\\', stderr);
        if (*s < 32 || *s >= 127)
            fprintf(stderr, "\\u%04x", (unsigned)*s);
        else
            fputc(*s, stderr);
    }
    fputc('"', stderr);
}

static void json_position(struct source_position p)
{
    fprintf(stderr, "{\"offset\":%zu,\"line\":%zu,\"column\":%zu}", p.offset, p.line, p.column);
}

static void diagnostic(char *const paths[], uint32_t id, const struct source_span *span,
                       const char *severity, const char *message)
{
    if (!json_diagnostics)
    {
        if (paths)
            fprintf(stderr, "%s", paths[id]);
        if (span)
            fprintf(stderr, ":%zu:%zu", span->start.line, span->start.column);
        if (paths)
            fprintf(stderr, ": %s: ", severity);
        fprintf(stderr, "%s\n", message);
        return;
    }
    fputs("{\"version\":1,\"severity\":", stderr);
    json_string(severity);
    fputs(",\"message\":", stderr);
    json_string(message);
    if (paths)
    {
        fprintf(stderr, ",\"sourceId\":%u,\"path\":", (unsigned)id);
        json_string(paths[id]);
    }
    if (span && span->start.line && span->end.line && span->end.offset >= span->start.offset)
    {
        fputs(",\"range\":{\"start\":", stderr);
        json_position(span->start);
        fputs(",\"end\":", stderr);
        json_position(span->end);
        fputc('}', stderr);
    }
    fputs("}\n", stderr);
}

/* IDs index the invocation's borrowed path list. A NULL position denotes
 * a file-level failure, even when the stream has already yielded bytes. */
static void report(char *const paths[], uint32_t id, const struct source_span *span,
                   const char *message)
{
    diagnostic(paths, id, span, "error", message);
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

struct program
{
    char *bytes;
    size_t length, lines, count;
    size_t *starts, *line_offsets;
};
static void locate(const struct program *p, struct source_span *site)
{
    if (!p)
        return;
    size_t unit = p->count - 1;
    while (unit && p->starts[unit] > site->start.offset)
        --unit;
    site->source_id = (uint32_t)unit;
    site->start.line -= p->line_offsets[unit];
    site->start.offset -= p->starts[unit];
    if (site->end.line > p->line_offsets[unit] && site->end.offset >= p->starts[unit])
    {
        site->end.line -= p->line_offsets[unit];
        site->end.offset -= p->starts[unit];
    }
    else
        site->end = site->start;
}
struct options
{
    struct program *program;
    bool parse, resolve, check, dump_ir, emit_c;
    enum shadow_mode shadow;
};
struct diagnostics
{
    char *const *paths;
    const struct program *program;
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
    locate(d->program, &use);
    locate(d->program, &related);
    diagnostic(d->paths, use.source_id, &use, severity, message);
    diagnostic(d->paths, related.source_id, &related, "note", note);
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
        struct diagnostics diagnostics = {paths, options.program, options.shadow};
        if (options.check)
        {
            struct semantic_error error;
            bool ok;
            if (options.dump_ir || options.emit_c || options.program)
            {
                struct ir_module module = {0};
                ok = ir_lower(&module, &file, NULL, options.shadow, name_event, &diagnostics,
                              &error);
                if (ok)
                {
                    if (options.program)
                        ok = emit_program(&module, stdout, &error, options.program->starts,
                                          options.program->count);
                    else
                        ok = options.emit_c ? emit_c11(&module, stdout, &error)
                                            : ir_dump(&module, stdout);
                    ok = ok && fflush(stdout) == 0;
                    if (!ok && !error.message)
                        report(paths, lexer.source_id, NULL,
                               options.dump_ir ? "cannot write IR" : "cannot write C");
                }
                ir_dispose(&module);
            }
            else
                ok = check_semantics(&file, NULL, options.shadow, name_event, &diagnostics, &error);
            if (!ok && error.message)
            {
                locate(options.program, &error.site);
                report(paths, error.site.source_id, &error.site, error.message);
            }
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
    report(paths, p.error_span.source_id, &p.error_span, message);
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
    if (options.program)
    {
        /* Parse each snapshot before joining so a declaration cannot cross files. */
        struct program *p = options.program;
        bool ok = check_syntax(paths, lexer, (struct options){0});
        if (ok)
        {
            char *grown =
                length < SIZE_MAX - p->length ? realloc(p->bytes, p->length + length + 1) : NULL;
            if (!grown)
            {
                report(paths, id, NULL, "cannot allocate program");
                ok = false;
            }
            else
            {
                p->bytes = grown;
                p->starts[id] = p->length;
                p->line_offsets[id] = p->lines;
                memcpy(grown + p->length, bytes, length);
                p->length += length;
                grown[p->length++] = '\n';
                for (size_t k = p->starts[id]; k < p->length; k++)
                    if (grown[k] == '\n')
                        ++p->lines;
            }
        }
        free(bytes);
        return ok;
    }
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
        report(paths, diagnostic.span.source_id, &diagnostic.span, lexer_message(diagnostic.kind));
    else if (status != EOF)
        report(paths, id, NULL, "lexer failure");
    free(bytes);
    return status == EOF;
}

int main(int argc, char **argv)
{
    struct options options = {0};
    struct program program = {0};
    int first = 1;
    for (; first < argc; first++)
    {
        const char *arg = argv[first];
        if (!strcmp(arg, "--"))
        {
            first++;
            break;
        }
        if (!strcmp(arg, "--diagnostics=json"))
            json_diagnostics = true;
        else if (!strcmp(arg, "--parse"))
            options.parse = true;
        else if (!strcmp(arg, "--resolve"))
            options.resolve = true;
        else if (!strcmp(arg, "--check"))
            options.resolve = options.check = true;
        else if (!strcmp(arg, "--dump-ir"))
            options.resolve = options.check = options.dump_ir = true;
        else if (!strcmp(arg, "--emit-program"))
        {
            options.program = &program;
            options.resolve = options.check = true;
        }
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
    if (argc <= first ||
        (options.emit_c && (options.dump_ir || options.program || argc - first != 1)) ||
        (options.program && options.dump_ir))
    {
        report(NULL, 0, NULL,
               "usage: arken [--parse|--resolve|--check|--dump-ir|--emit-c|--emit-program] "
               "[-Wshadow|-Werror=shadow] SOURCE...");
        return EXIT_FAILURE;
    }
    if (options.program)
    {
        program.count = (size_t)(argc - first);
        program.starts = calloc(program.count, sizeof(size_t));
        program.line_offsets = calloc(program.count, sizeof(size_t));
        if (!program.starts || !program.line_offsets)
        {
            free(program.starts);
            free(program.line_offsets);
            report(NULL, 0, NULL, "cannot allocate program map");
            return EXIT_FAILURE;
        }
    }
    int result = EXIT_SUCCESS;
    for (int i = first; i < argc; ++i)
    {
        if (!check_source(argv + first, (uint32_t)(i - first), options))
            result = EXIT_FAILURE;
    }
    if (options.program)
    {
        if (result == EXIT_SUCCESS &&
            !check_syntax(argv + first, (struct lexer){program.bytes, program.length, 0, {0, 1, 1}},
                          options))
            result = EXIT_FAILURE;
        free(program.bytes);
        free(program.starts);
        free(program.line_offsets);
    }
    return result;
}
