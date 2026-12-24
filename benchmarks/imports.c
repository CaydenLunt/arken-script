/* Standalone POSIX resolver benchmark. Fixtures are built outside timing. */
#define _POSIX_C_SOURCE 200809L
#include "../compiler/frontend/parser/parser.h"
#include "../compiler/frontend/resolver.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void require(bool ok)
{
    if (!ok)
        abort();
}

static struct resolve_module parse(struct ast *tree, const char *name, const char *src, uint32_t id)
{
    struct parser p = {0};
    p.lexer = (struct lexer){src, strlen(src), id, {0, 1, 1}};
    ast_id root;
    require(parser_advance(&p) == PARSER_SUCCESS);
    require(parser_parse_source(&p, tree, &root) == PARSER_SUCCESS);
    return (struct resolve_module){
        .name = name, .tree = tree, .bytes = src, .root = root, .site = ast_get(tree, root)->span};
}

static double now(void)
{
    struct timespec ts;
    require(clock_gettime(CLOCK_MONOTONIC, &ts) == 0);
    return ts.tv_sec * 1e6 + ts.tv_nsec / 1e3;
}

static void measure(const char *label, size_t a, size_t b, struct resolve_module *files,
                    size_t count, enum resolve_status expected)
{
    printf("%s %zu %zu", label, a, b);
    for (int i = -2; i < 7; ++i)
    {
        double start = now();
        enum resolve_status result = resolve_names(files, count, SHADOW_OFF, NULL, NULL);
        double elapsed = now() - start;
        require(result == expected);
        if (i >= 0)
            printf(" %.3f", elapsed);
    }
    puts("");
}

static void graph(size_t count)
{
    struct resolve_module *files = calloc(count, sizeof *files);
    struct resolve_import *edges = calloc(count, sizeof *edges);
    struct ast *trees = calloc(count, sizeof *trees);
    char(*names)[32] = calloc(count, sizeof *names);
    require(files && edges && trees && names);
    for (size_t i = 0; i < count; ++i)
    {
        snprintf(names[i], sizeof names[i], "Pkg.M%zu", i);
        files[i] = parse(&trees[i], names[i], "", (uint32_t)i);
        edges[i].module = names[(i + 1) % count];
        edges[i].site = files[i].site;
    }
    measure("empty", count, 0, files, count, RESOLVE_OK);
    files[0].imports = edges;
    files[0].import_count = 31;
    measure("fan", count, 31, files, count, RESOLVE_OK);
    files[0].import_count = count - 1;
    measure("fan", count, count - 1, files, count, RESOLVE_OK);
    for (size_t i = 0; i < count; ++i)
    {
        files[i].imports = &edges[i];
        files[i].import_count = i + 1 < count;
    }
    measure("chain", count, count - 1, files, count, RESOLVE_OK);
    files[count - 1].import_count = 1;
    measure("cycle", count, count, files, count, RESOLVE_FAILED);
    for (size_t i = 0; i < count; ++i)
        ast_dispose(&trees[i]);
    free(names);
    free(trees);
    free(edges);
    free(files);
}

static void members(size_t exports, size_t refs)
{
    char lib[24000], app[50000];
    size_t pos = 0;
    for (int i = 0; i < 1000; ++i)
        pos += (size_t)sprintf(lib + pos, "void f%d(){}", i);
    strcpy(app, "void run(){");
    for (size_t i = 0; i < refs; ++i)
        strcat(app, "Lib.f999();");
    strcat(app, "}");
    struct ast a = {0}, b = {0};
    struct resolve_module files[] = {parse(&a, "Lib", lib, 0), parse(&b, "App", app, 1)};
    ast_id ids[1000], id = ast_get(&a, files[0].root)->first;
    for (size_t i = 0; i < 1000; ++i)
    {
        ids[i] = id;
        id = ast_get(&a, id)->next;
    }
    files[0].exports = ids + 1000 - exports;
    files[0].export_count = exports;
    struct resolve_import edge = {"Lib", NULL, files[1].site};
    files[1].imports = &edge;
    files[1].import_count = 1;
    measure("members", exports, refs, files, 2, RESOLVE_OK);
    ast_dispose(&a);
    ast_dispose(&b);
}

int main(void)
{
    graph(128);
    graph(2048);
    members(1, 1);
    members(1000, 1);
    members(1, 4000);
    members(1000, 4000);
}
