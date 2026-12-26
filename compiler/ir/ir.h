#ifndef ARKEN_IR_H
#define ARKEN_IR_H
#include "../frontend/semantic.h"
#include <stdio.h>

/* Function, block and slot IDs are one-based. Zero means absent.
   Slots and blocks are local to a function. The first arity slots are
   parameters. The remaining slots hold locals or temporary values. */
struct ir_type
{
    enum token_type type;
    size_t error;
};
enum ir_op
{
    IR_LITERAL,
    IR_COPY,
    IR_UNARY,
    IR_BINARY,
    IR_CALL,
    IR_WRITE_STDOUT,
    IR_DISMISS,
    IR_HANDLE_OK,
    IR_HANDLE_ERROR,
    /* Terminators. Checked operations define dst on the success edge only. */
    IR_JUMP,
    IR_BRANCH,
    IR_CHECK,
    IR_CONVERT,
    IR_RESULT,
    IR_RETURN,
    IR_PROPAGATE,
    IR_TRAP,
    IR_UNREACHABLE
};
struct ir_inst
{
    enum ir_op op;
    enum token_type token;
    struct source_span site;
    size_t dst, a, b;
    size_t yes, no;
    size_t callee, argc;
    size_t *args;
};
struct ir_block
{
    struct ir_inst *code;
    size_t count, capacity;
};
struct ir_function
{
    struct source_span name;
    struct ir_type result;
    struct ir_type *slots;
    size_t arity, slot_count, slot_capacity;
    struct ir_block *blocks;
    size_t count, capacity;
};
struct ir_module
{
    char *source;
    size_t length;
    uint32_t source_id;
    struct ir_function *functions;
    size_t count;
};
/* Pass a fresh zeroed owner. On success it owns all arrays and a source
   snapshot. On failure it is empty. Borrow the metadata as in semantic.h. */
bool ir_lower(struct ir_module *out, const struct resolve_module *file,
              const struct semantic_info *metadata, enum shadow_mode shadow,
              resolve_listener listener, void *context, struct semantic_error *error);
void ir_dispose(struct ir_module *module);
/* Verify an owned module with intact allocations and array extents. */
bool ir_verify(const struct ir_module *module, struct semantic_error *error);
bool ir_dump(const struct ir_module *module, FILE *output);
#endif
