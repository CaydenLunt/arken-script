#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")/../.."
baseline=6e5215067d10047e1c8a3983329d6f22713b6457
validator=compiler/frontend/validator
lexer=compiler/frontend/lexer
build="$(mktemp -d "${TMPDIR:-/tmp}/arken-diff.XXXXXX")"
trap 'rm -rf -- "$build"' EXIT
if ! git show "$baseline:$validator/validator.c" > "$build/reference.c"; then
    echo "The differential check requires Git history containing $baseline." >&2
    exit 1
fi

# Share the public API and stack implementation to isolate the scanner change.
cc=("${CC:-cc}" -std=c11 -Wall -Wextra -Werror -pedantic -I"$validator")
"${cc[@]}" -Dvalidator_validate=reference_functions \
    -Dvalidator_validate_delimiters=reference_delimiters \
    -c "$build/reference.c" -o "$build/reference.o"
"${cc[@]}" tests/validator/differential.c "$build/reference.o" \
    "$validator/validator.c" "$validator/linked_list.c" "$lexer/lexer.c" -o "$build/compare"
"$build/compare"
