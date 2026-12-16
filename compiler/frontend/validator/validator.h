#ifndef ARKEN_VALIDATOR_H
#define ARKEN_VALIDATOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

typedef struct ValidatorDiagnostic
{
    size_t line;
    size_t column;
    const char *message;
} ValidatorDiagnostic;

/* Both checks reject raw NUL, including in skipped text, at its one-based
 * byte position. A textual backslash and zero are two source bytes. */

/* Validate the documented function-syntax subset from the stream's current
 * position. Caller owns the stream. Diagnostic is required and is reset on
 * success. Byte-based line/column positions are one-based. */
bool validator_validate(FILE *source, ValidatorDiagnostic *diagnostic);

/* Structural check only; does not validate the language grammar. */
bool validator_validate_delimiters(FILE *source, ValidatorDiagnostic *diagnostic);

#endif
