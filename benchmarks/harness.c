#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif
#include "../compiler/frontend/parser/parser.h"
#include "../compiler/frontend/resolver.h"

enum parser_status replay_advance(struct parser *);
enum parser_status replay_source(struct parser *, struct ast *, ast_id *);
#ifdef PROBE
extern size_t peak_bytes, allocation_calls;
void begin_probe(void);
#endif

static void require(int ok, const char *why)
{
    if (!ok)
    {
        fprintf(stderr, "benchmark: %s\n", why);
        exit(EXIT_FAILURE);
    }
}

static uint64_t ticks(void)
{
#ifdef _WIN32
    LARGE_INTEGER now;
    require(QueryPerformanceCounter(&now) != 0, "QPC failed");
    return (uint64_t)now.QuadPart;
#else
    struct timespec now;
    require(clock_gettime(CLOCK_MONOTONIC, &now) == 0, "monotonic clock failed");
    return (uint64_t)now.tv_sec * 1000000000u + (uint64_t)now.tv_nsec;
#endif
}

static uint64_t frequency(void)
{
#ifdef _WIN32
    LARGE_INTEGER freq;
    require(QueryPerformanceFrequency(&freq) && freq.QuadPart > 0, "QPC frequency unavailable");
    return (uint64_t)freq.QuadPart;
#else
    return 1000000000u;
#endif
}

enum stage
{
    LEX,
    PARSE,
    RESOLVE,
    FRONTEND
};
struct input
{
    char *bytes;
    size_t length;
    struct token *tokens;
    size_t count;
    struct parser parser;
    struct ast tree;
};
struct job
{
    enum stage stage;
    size_t files;
    struct input inputs[2];
    struct resolve_module modules[2];
    struct resolve_import import;
    ast_id exported;
    size_t references, cross_file;
};

static struct lexer reader(struct input *in, uint32_t id)
{
    return (struct lexer){in->bytes, in->length, id, {0, 1, 1}};
}

static void load(struct job *job, uint32_t id, const char *path)
{
    struct input *in = &job->inputs[id];
    FILE *file = fopen(path, "rb");
    require(file && fseek(file, 0, SEEK_END) == 0, "opening fixture");
    long length = ftell(file);
    require(length > 0 && fseek(file, 0, SEEK_SET) == 0, "reading length");
    in->length = (size_t)length;
    in->bytes = malloc(in->length);
    require(in->bytes && fread(in->bytes, 1, in->length, file) == in->length && fclose(file) == 0,
            "reading fixture");
    struct lexer scan = reader(in, id);
    struct token t;
    struct lexer_diagnostic d;
    size_t capacity = 0;
    for (;;)
    {
        int rc = lexer_next_token(&scan, &t, &d);
        require(rc == 0 || rc == EOF, "fixture failed lexing");
        if (job->stage == PARSE)
        {
            if (in->count == capacity)
            {
                capacity = capacity ? 2 * capacity : 256;
                require(capacity <= SIZE_MAX / sizeof t, "token overflow");
                in->tokens = realloc(in->tokens, capacity * sizeof t);
                require(in->tokens != NULL, "token cache");
            }
            in->tokens[in->count] = t;
        }
        in->count++;
        if (rc == EOF)
            break;
    }
    require(t.type == TOKEN_EOF && t.span.end.offset == in->length, "incomplete lexer input");
    job->modules[id] = (struct resolve_module){
        .name = id ? "App" : "Lib.Math", .site = t.span, .bytes = in->bytes, .tree = &in->tree};
}

static void prepare(struct job *job)
{
    for (uint32_t i = 0; i < job->files; i++)
    {
        struct input *in = &job->inputs[i];
        in->parser = (struct parser){0};
        in->parser.lexer = reader(in, i);
        if (job->stage == PARSE)
        {
            in->parser.lexer.source = (const char *)in->tokens;
            in->parser.lexer.length = in->count;
        }
    }
}

static void record(void *ctx, enum resolve_event event, struct source_span use,
                   struct source_span target)
{
    struct job *job = ctx;
    require(event == RESOLVED_NAME, "resolver diagnostic");
    require(use.source_id < job->files && target.source_id < job->files, "invalid source ID");
    size_t length = use.end.offset - use.start.offset;
    require(use.end.offset <= job->inputs[use.source_id].length && length > 0 &&
                use.start.offset < use.end.offset &&
                target.end.offset <= job->inputs[target.source_id].length &&
                target.start.offset <= target.end.offset,
            "invalid reference span");
    const char *word = job->inputs[use.source_id].bytes + use.start.offset;
    if (length == 4 && !memcmp(word, "Math", 4))
        require(target.start.offset == job->modules[0].site.start.offset, "wrong qualifier");
    else
        require(
            length == target.end.offset - target.start.offset &&
                !memcmp(word, job->inputs[target.source_id].bytes + target.start.offset, length),
            "wrong reference target");
    job->references++;
    if (use.source_id != target.source_id)
    {
        require(use.source_id == 1 && target.source_id == 0, "unexpected module binding");
        job->cross_file++;
    }
}

static void bind_export(struct job *job)
{
    const struct ast *lib = &job->inputs[0].tree;
    for (ast_id id = ast_get(lib, job->modules[0].root)->first; id; id = ast_get(lib, id)->next)
        job->exported = id;
}

static size_t execute(struct job *job, int validate)
{
    size_t tokens = 0;
    if (job->stage != RESOLVE)
    {
        for (size_t i = 0; i < job->files; i++)
        {
            struct input *in = &job->inputs[i];
            struct parser *p = &in->parser;
            if (job->stage == LEX)
            {
                struct token t;
                struct lexer_diagnostic d;
                int rc;
                while ((rc = lexer_next_token(&p->lexer, &t, &d)) == 0)
                    tokens++;
                require(rc == EOF, "lexing failed");
            }
            else
            {
                ast_id *root = &job->modules[i].root;
                if (job->stage == PARSE)
                {
                    require(replay_advance(p) == PARSER_SUCCESS &&
                                replay_source(p, &in->tree, root) == PARSER_SUCCESS,
                            "token replay failed");
                }
                else
                {
                    require(parser_advance(p) == PARSER_SUCCESS &&
                                parser_parse_source(p, &in->tree, root) == PARSER_SUCCESS,
                            "parsing failed");
                }
            }
        }
    }
    if (job->stage == RESOLVE || job->stage == FRONTEND)
    {
        if (job->stage == FRONTEND && job->files == 2)
            bind_export(job);
        require(resolve_names(job->modules, job->files, SHADOW_OFF, validate ? record : NULL,
                              job) == RESOLVE_OK,
                "resolution failed");
    }
    return tokens;
}

static size_t number(const char *arg)
{
    char *end;
    long value = strtol(arg, &end, 10);
    require(*arg && !*end && value > 0 && value <= 1000000, "invalid count");
    return (size_t)value;
}

int main(int argc, char **argv)
{
    require(argc == 5 || argc == 6, "stage warmups repetitions source [consumer]");
    struct job job = {0};
    const char *names[] = {"lexer", "parser", "resolver", "frontend"};
    size_t stage = 0;
    while (stage < 4 && strcmp(argv[1], names[stage]))
        stage++;
    require(stage < 4, "unknown stage");
    job.stage = (enum stage)stage;
    size_t warmups = number(argv[2]), reps = number(argv[3]);
    job.files = (size_t)argc - 4;
    size_t expected = 0;
    for (uint32_t i = 0; i < job.files; i++)
    {
        load(&job, i, argv[4 + i]);
        expected += job.inputs[i].count - 1;
    }
    if (job.files == 2)
    {
        job.modules[0].exports = &job.exported;
        job.modules[0].export_count = 1;
        job.import = (struct resolve_import){"Lib.Math", NULL, job.modules[1].site};
        job.modules[1].imports = &job.import;
        job.modules[1].import_count = 1;
    }
    /* A function ID belongs to one tree. Bind the last function once for
     * isolated resolution, or once per fresh tree in the full frontend. */
    if (job.stage == RESOLVE)
    {
        prepare(&job);
        for (size_t i = 0; i < job.files; i++)
        {
            struct input *in = &job.inputs[i];
            require(parser_advance(&in->parser) == PARSER_SUCCESS &&
                        parser_parse_source(&in->parser, &in->tree, &job.modules[i].root) ==
                            PARSER_SUCCESS,
                    "preparse failed");
        }
        if (job.files == 2)
            bind_export(&job);
    }
    uint64_t freq = frequency();
    printf("{\"frequency\":%llu,\"ticks\":[", (unsigned long long)freq);
    size_t nodes = 0, declarations = 0;
#ifdef PROBE
    warmups = reps = 0;
#endif
    for (size_t iteration = 0; iteration <= warmups + reps; iteration++)
    {
        prepare(&job);
#ifdef PROBE
        begin_probe();
#endif
        uint64_t start = ticks();
        size_t tokens = execute(&job, iteration == 0);
        uint64_t stop = ticks();
        require(stop >= start, "clock moved backwards");
        if (job.stage == LEX)
            require(tokens == expected, "wrong token count");
        else
        {
            size_t count = 0;
            for (size_t i = 0; i < job.files; i++)
            {
                struct input *in = &job.inputs[i];
                const struct ast_node *root = ast_get(&in->tree, job.modules[i].root);
                require(root && root->kind == AST_SOURCE && root->span.end.offset == in->length,
                        "invalid syntax tree");
                count += in->tree.count;
                if (iteration == 0)
                    for (size_t k = 0; k < in->tree.count; k++)
                    {
                        enum ast_kind kind = in->tree.nodes[k].kind;
                        if (kind == AST_FUNCTION || kind == AST_LOCAL)
                            declarations++;
                    }
                if (job.stage != RESOLVE)
                    ast_dispose(&in->tree);
            }
            if (iteration == 0)
                nodes = count;
            require(count == nodes, "unstable AST count");
        }
        if (iteration > warmups)
            printf("%s%llu", iteration == warmups + 1 ? "" : ",",
                   (unsigned long long)(stop - start));
    }
    printf(
        "],\"tokens\":%zu,\"nodes\":%zu,\"declarations\":%zu,\"references\":%zu,\"cross_file\":%zu",
        expected, nodes, declarations, job.references, job.cross_file);
#ifdef PROBE
    printf(",\"peak_bytes\":%zu,\"allocation_calls\":%zu", peak_bytes, allocation_calls);
#endif
    puts("}");
    for (size_t i = 0; i < job.files; i++)
    {
        ast_dispose(&job.inputs[i].tree);
        free(job.inputs[i].tokens);
        free(job.inputs[i].bytes);
    }
    return 0;
}
