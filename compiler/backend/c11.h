#ifndef ARKEN_C11_H
#define ARKEN_C11_H
#include "../ir/ir.h"

/* Input is the verified module returned by ir_lower. */
bool emit_c11(const struct ir_module *module, FILE *out, struct semantic_error *error);
#endif
