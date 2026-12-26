#ifndef ARKEN_C11_H
#define ARKEN_C11_H
#include "../ir/ir.h"

/* Input is the verified module returned by ir_lower. */
bool emit_c11(const struct ir_module *module, FILE *out, struct semantic_error *error);
/* C translation units selected by zero-based ARK_UNIT, startup last. */
bool emit_program(const struct ir_module *m, FILE *out, struct semantic_error *error,
                  const size_t *starts, size_t count);
#endif
