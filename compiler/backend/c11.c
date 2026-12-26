#include "c11.h"
#include <inttypes.h>
#include <string.h>

static const char *ctype_name(struct ir_type t)
{
    if (t.error)
        return NULL;
    switch (t.type)
    {
    case TOKEN_KW_INT8:
        return "int8_t";
    case TOKEN_KW_INT16:
        return "int16_t";
    case TOKEN_KW_INT32:
        return "int32_t";
    case TOKEN_KW_INT64:
        return "int64_t";
    case TOKEN_KW_UINT8:
        return "uint8_t";
    case TOKEN_KW_UINT16:
        return "uint16_t";
    case TOKEN_KW_UINT32:
        return "uint32_t";
    case TOKEN_KW_UINT64:
        return "uint64_t";
    case TOKEN_KW_BOOL:
        return "_Bool";
    case TOKEN_KW_VOID:
        return "void";
    default:
        return NULL;
    }
}

static void name(FILE *out, const struct ir_module *m, const struct ir_function *f)
{
    fputs("ark_fn_", out);
    fwrite(m->source + f->name.start.offset, 1, f->name.end.offset - f->name.start.offset, out);
}

static void signature(FILE *out, const struct ir_module *m, const struct ir_function *f)
{
    fprintf(out, "%s ", ctype_name(f->result));
    name(out, m, f);
    fputc('(', out);
    if (!f->arity)
        fputs("void", out);
    for (size_t k = 0; k < f->arity; ++k)
        fprintf(out, "%s%s v%zu", k ? ", " : "", ctype_name(f->slots[k]), k + 1);
    fputc(')', out);
}

static void literal(FILE *out, const struct ir_module *m, const struct ir_inst *i,
                    enum token_type type)
{
    size_t start = i->site.start.offset;
    if (type == TOKEN_KW_BOOL)
        fprintf(out, "%d", m->source[start] == 't');
    else
    {
        /* Verified decimal digits. Avoid C octal and out-of-range signed tokens. */
        uint64_t n = 0;
        for (size_t k = start; k < i->site.end.offset; ++k)
            n = n * 10 + (unsigned)(m->source[k] - '0');
        if (i->token == TOKEN_MINUS && n)
            fprintf(out, "(-%" PRIu64 "LL - 1)", n - 1);
        else
            fprintf(out, "%" PRIu64 "ULL", n);
    }
}

static void checked(FILE *out, const struct ir_function *f, const struct ir_inst *i)
{
    if (i->token == TOKEN_SLASH || i->token == TOKEN_PERCENT)
    {
        fprintf(out, "if (!v%zu) goto b%zu;\n", i->b, i->no);
        struct ir_type t = f->slots[i->dst - 1];
        if (t.type >= TOKEN_KW_INT8 && t.type <= TOKEN_KW_INT64)
        {
            fprintf(out, "if (v%zu == (-%" PRIu64 "LL - 1) && v%zu == -1) ", i->a,
                    semantic_integer_limit(t.type, false), i->b);
            if (i->token == TOKEN_PERCENT)
                fprintf(out, "{ v%zu = 0; goto b%zu; }\n", i->dst, i->yes);
            else
                fprintf(out, "goto b%zu;\n", i->no);
        }
        fprintf(out, "v%zu = v%zu %c v%zu;\n", i->dst, i->a, i->token == TOKEN_SLASH ? '/' : '%',
                i->b);
    }
    else
    {
        /* GCC checks the mathematical result against the destination type.
           Adding zero also checks conversions across widths and signedness. */
        const char *op = i->token == TOKEN_STAR ? "mul" : i->token == TOKEN_MINUS ? "sub" : "add";
        fprintf(out, "if (__builtin_%s_overflow(", op);
        if (i->b)
            fprintf(out, "v%zu, v%zu", i->a, i->b);
        else
            fprintf(out, "0, v%zu", i->a);
        fprintf(out, ", &v%zu)) goto b%zu;\n", i->dst, i->no);
    }
    fprintf(out, "goto b%zu;\n", i->yes);
}

static const char *comparison(enum token_type token)
{
    switch (token)
    {
    case TOKEN_EQUAL:
        return "==";
    case TOKEN_NOT_EQUAL:
        return "!=";
    case TOKEN_LESS:
        return "<";
    case TOKEN_LESS_EQUAL:
        return "<=";
    case TOKEN_GREATER:
        return ">";
    case TOKEN_GREATER_EQUAL:
        return ">=";
    default:
        return NULL;
    }
}

static bool instruction(FILE *out, const struct ir_module *m, const struct ir_function *f,
                        const struct ir_inst *i)
{
    switch (i->op)
    {
    case IR_LITERAL:
        fprintf(out, "v%zu = ", i->dst);
        literal(out, m, i, f->slots[i->dst - 1].type);
        break;
    case IR_COPY:
    case IR_UNARY:
        fprintf(out, "v%zu = %sv%zu", i->dst, i->token == TOKEN_NOT ? "!" : "", i->a);
        break;
    case IR_BINARY:
        if (!comparison(i->token))
            return false;
        fprintf(out, "v%zu = v%zu %s v%zu", i->dst, i->a, comparison(i->token), i->b);
        break;
    case IR_CHECK:
    case IR_CONVERT:
        checked(out, f, i);
        return true;
    case IR_WRITE_STDOUT:
    {
        /* Fixed-width octal avoids C escape merging and trigraph translation. */
        size_t length = 0;
        fprintf(out, "v%zu = ark_write_stdout((const unsigned char *)\"", i->dst);
        for (size_t k = i->site.start.offset + 1; k < i->site.end.offset - 1; ++k)
        {
            int byte = m->source[k];
            if (byte == '\\')
                byte = lexer_decode_escape(m->source[++k]);
            fprintf(out, "\\%03o", (unsigned)byte);
            ++length;
        }
        fprintf(out, "\", %zu)", length);
        break;
    }
    case IR_CALL:
        if (i->dst)
            fprintf(out, "v%zu = ", i->dst);
        name(out, m, &m->functions[i->callee - 1]);
        fputc('(', out);
        for (size_t k = 0; k < i->argc; ++k)
            fprintf(out, "%sv%zu", k ? ", " : "", i->args[k]);
        fputc(')', out);
        break;
    case IR_BRANCH:
        fprintf(out, "if (v%zu) goto b%zu; else goto b%zu", i->a, i->yes, i->no);
        break;
    case IR_JUMP:
        fprintf(out, "goto b%zu", i->yes);
        break;
    case IR_RETURN:
        fputs("return", out);
        if (i->a)
            fprintf(out, " v%zu", i->a);
        break;
    case IR_UNREACHABLE:
    case IR_TRAP:
        fputs("__builtin_trap()", out);
        break;
    default:
        return false;
    }
    fputs(";\n", out);
    return true;
}

bool emit_c11(const struct ir_module *m, FILE *out, struct semantic_error *error)
{
    return emit_program(m, out, error, NULL, 0);
}
bool emit_program(const struct ir_module *m, FILE *out, struct semantic_error *error,
                  const size_t *starts, size_t count)
{
    bool entry = false;
    size_t unit = 0;
    for (size_t n = 0; n < m->count; ++n)
    {
        const struct ir_function *f = &m->functions[n];
        if (count && f->name.end.offset - f->name.start.offset == 4 &&
            !memcmp(m->source + f->name.start.offset, "main", 4))
        {
            if (f->arity || f->result.type != TOKEN_KW_INT32 || f->result.error)
            {
                error->site = f->name;
                error->message = "expected int32 main()";
                return false;
            }
            entry = true;
        }
        bool supported = ctype_name(f->result) != NULL;
        for (size_t k = 0; k < f->slot_count && supported; ++k)
            supported = ctype_name(f->slots[k]) != NULL;
        if (!supported)
        {
            error->site = f->name;
            error->message =
                "native backend supports only integer and bool values and void returns";
            return false;
        }
    }
    if (count && !entry)
    {
        error->site = (struct source_span){.start = {0, 1, 1}};
        error->message = "missing int32 main()";
        return false;
    }
    fputs("#include <stdint.h>\n#include <stddef.h>\n"
          "int32_t ark_write_stdout(const unsigned char *, size_t);\n",
          out);
    for (size_t n = 0; n < m->count; ++n)
    {
        signature(out, m, &m->functions[n]);
        fputs(";\n", out);
    }
    for (size_t n = 0; n < m->count; ++n)
    {
        const struct ir_function *f = &m->functions[n];
        if (count)
        {
            while (unit + 1 < count && starts[unit + 1] <= f->name.start.offset)
                ++unit;
            fprintf(out, "#if ARK_UNIT == %zu\n", unit);
        }
        signature(out, m, f);
        fputs("\n{\n", out);
        for (size_t k = f->arity; k < f->slot_count; ++k)
            fprintf(out, "%s v%zu;\n", ctype_name(f->slots[k]), k + 1);
        fputs("goto b1;\n", out);
        for (size_t b = 0; b < f->count; ++b)
        {
            fprintf(out, "b%zu:\n", b + 1);
            for (size_t k = 0; k < f->blocks[b].count; ++k)
            {
                const struct ir_inst *i = &f->blocks[b].code[k];
                if (!instruction(out, m, f, i))
                {
                    error->site = i->site;
                    error->message = "unsupported native instruction";
                    return false;
                }
            }
        }
        fputs("}\n", out);
        if (count)
            fputs("#endif\n", out);
    }
    if (count)
        fprintf(out, "#if ARK_UNIT == %zu\nint main(void) { return ark_fn_main(); }\n#endif\n",
                count);
    return !ferror(out);
}
