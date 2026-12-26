#include "ir.h"

static const char *type_name(enum token_type type)
{
    switch (type)
    {
    case TOKEN_KW_INT8:
        return "int8";
    case TOKEN_KW_INT16:
        return "int16";
    case TOKEN_KW_INT32:
        return "int32";
    case TOKEN_KW_INT64:
        return "int64";
    case TOKEN_KW_UINT8:
        return "uint8";
    case TOKEN_KW_UINT16:
        return "uint16";
    case TOKEN_KW_UINT32:
        return "uint32";
    case TOKEN_KW_UINT64:
        return "uint64";
    case TOKEN_KW_FLOAT32:
        return "float32";
    case TOKEN_KW_FLOAT64:
        return "float64";
    case TOKEN_KW_STRING:
        return "string";
    case TOKEN_KW_CHAR:
        return "char";
    case TOKEN_KW_BOOL:
        return "bool";
    case TOKEN_KW_VOID:
        return "void";
    default:
        return "?";
    }
}
static void type(FILE *out, struct ir_type t)
{
    fputs(type_name(t.type), out);
    if (t.error)
        fprintf(out, "!%zu", t.error);
}
static const char *operator_name(enum token_type t)
{
    switch (t)
    {
    case TOKEN_PLUS:
        return "+";
    case TOKEN_MINUS:
        return "-";
    case TOKEN_STAR:
        return "*";
    case TOKEN_SLASH:
        return "/";
    case TOKEN_PERCENT:
        return "%";
    case TOKEN_NOT:
        return "!";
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
        return "?";
    }
}
static void slice(FILE *out, const struct ir_module *m, struct source_span s)
{
    fwrite(m->source + s.start.offset, 1, s.end.offset - s.start.offset, out);
}
bool ir_dump(const struct ir_module *m, FILE *out)
{
    static const char *const names[] = {
        "literal", "copy",      "unary",        "binary",    "call",   "write_stdout",
        "dismiss", "handle.ok", "handle.error", "jump",      "branch", "check",
        "convert", "result",    "return",       "propagate", "trap",   "unreachable"};
    _Static_assert(sizeof names / sizeof *names == IR_UNREACHABLE + 1, "missing IR opcode name");
    struct semantic_error e;
    if (!out || !ir_verify(m, &e))
        return false;
    for (size_t i = 0; i < m->count; i++)
    {
        const struct ir_function *f = &m->functions[i];
        fprintf(out, "fn f%zu ", i + 1);
        slice(out, m, f->name);
        fprintf(out, "/%zu ", f->arity);
        type(out, f->result);
        fputc('\n', out);
        for (size_t j = 0; j < f->slot_count; j++)
        {
            fprintf(out, "  v%zu ", j + 1);
            type(out, f->slots[j]);
            fputc('\n', out);
        }
        for (size_t j = 0; j < f->count; j++)
        {
            const struct ir_block *bb = &f->blocks[j];
            fprintf(out, "b%zu\n", j + 1);
            for (size_t k = 0; k < bb->count; k++)
            {
                const struct ir_inst *ins = &bb->code[k];
                fputs("  ", out);
                if (ins->dst)
                    fprintf(out, "v%zu = ", ins->dst);
                fputs(names[ins->op], out);
                if (ins->token)
                    fprintf(out, " %s", operator_name(ins->token));
                if (ins->op == IR_LITERAL)
                {
                    fputc(' ', out);
                    slice(out, m, ins->site);
                }
                if (ins->callee)
                    fprintf(out, " f%zu", ins->callee);
                for (size_t a = 0; a < ins->argc; a++)
                    fprintf(out, " v%zu", ins->args[a]);
                if (ins->a)
                    fprintf(out, " v%zu", ins->a);
                if (ins->b)
                    fprintf(out, " v%zu", ins->b);
                if (ins->yes)
                    fprintf(out, " b%zu", ins->yes);
                if (ins->no)
                    fprintf(out, " b%zu", ins->no);
                fprintf(out, " @%u:%zu..%zu\n", (unsigned)ins->site.source_id,
                        ins->site.start.offset, ins->site.end.offset);
            }
        }
    }
    return !ferror(out);
}
