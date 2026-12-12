#!/usr/bin/env bash
set -Eeuo pipefail
IFS=$'\n\t'

check_only=false
if (( $# == 1 )) && [[ $1 == --check ]]; then
    check_only=true
elif (( $# > 0 )); then
    printf 'Usage: %s [--check]\n' "$0" >&2
    exit 2
fi

# Ensure clang-format is available before starting
if ! command -v clang-format >/dev/null 2>&1; then
    printf 'Error: clang-format is not installed or not in PATH.\n' >&2
    exit 1
fi

mapfile -d '' -t files < <(
    find -P . \
        -path '*/.*' -prune -o \
        -type f \( -name '*.c' -o -name '*.h' \) \
        -print0
)

exit_status=0

for file in "${files[@]}"; do
    if [[ -L "$file" || ! -f "$file" ]]; then
        printf 'Skipping unsafe or missing target: %q\n' "$file" >&2
        exit_status=1
        continue
    fi

    if [[ $check_only == true ]]; then
        clang-format --dry-run -Werror -- "$file" || exit_status=1
    elif clang-format --dry-run -Werror -- "$file" >/dev/null 2>&1; then
        printf 'OK: %q\n' "$file"
    else
        printf 'Formatting: %q\n' "$file"
        if clang-format -i -- "$file"; then
            printf 'Formatted: %q\n' "$file"
        else
            printf 'ERROR: Failed to format %q\n' "$file" >&2
            exit_status=1
        fi
    fi
done

exit "$exit_status"
