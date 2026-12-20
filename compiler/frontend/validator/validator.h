#ifndef ARKEN_VALIDATOR_H
#define ARKEN_VALIDATOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

typedef enum ValidatorDiagnosticCode
{
    VALIDATOR_DIAG_NONE = 0,
    VALIDATOR_DIAG_LEXICAL = 1,
    VALIDATOR_DIAG_DELIMITER = 2,
    VALIDATOR_DIAG_SYNTAX = 3,
    VALIDATOR_DIAG_IO = 4,
    VALIDATOR_DIAG_ALLOCATION = 5,
    VALIDATOR_DIAG_POSITION_OVERFLOW = 6
} ValidatorDiagnosticCode;

typedef struct ValidatorDiagnostic
{
    size_t line;
    size_t column;
    const char *message;
    ValidatorDiagnosticCode code;
    /* Structural errors only. Zero means the corresponding delimiter is absent. */
    char actual_closer;
    char expected_closer;
    size_t opening_line;
    size_t opening_column;
} ValidatorDiagnostic;

/* Like snprintf. Returns -1 for a missing diagnostic or invalid buffer. */
int validator_format_diagnostic(const ValidatorDiagnostic *diagnostic, char *buffer,
                                size_t capacity);

/* Both checks reject raw NUL, including in skipped text, at its one-based
 * byte position. A textual backslash and zero are two source bytes. */

/* Validate the documented function-syntax subset from the stream's current
 * position. Caller owns the stream. Diagnostic is required and is reset on
 * success. Byte-based line/column positions are one-based. */
bool validator_validate(FILE *source, ValidatorDiagnostic *diagnostic);

/* Structural check only; does not validate the language grammar. */
bool validator_validate_delimiters(FILE *source, ValidatorDiagnostic *diagnostic);

#endif
