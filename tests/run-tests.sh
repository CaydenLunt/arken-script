#!/usr/bin/env bash
set -euo pipefail

tests_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
production="$tests_dir/../compiler/frontend/validator/linked_list.c"
compiler="${CC:-cc}"
sanitizer_flags=()
if [[ "${SANITIZE:-0}" == "1" ]]; then
    case "${compiler##*/}" in
        cl|cl.exe)
            printf 'SANITIZE=1 requires GCC or Clang\n' >&2
            exit 1
            ;;
    esac
    sanitizer_flags=(-g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
fi
keep_artifacts=0
if (( $# == 1 )) && [[ $1 == --keep-artifacts ]]; then
    keep_artifacts=1
elif (( $# )); then
    printf 'Usage: %s [--keep-artifacts]\n' "$0" >&2
    exit 2
fi

finish_build() {
    local status=$?
    if (( status == 0 && !keep_artifacts )); then
        # Windows requires leaving the build directory before removing it.
        if cd -- "$tests_dir" && rm -rf -- "$build"; then
            return 0
        fi
        printf 'Failed to clean up test build\n' >&2
        status=1
    fi
    printf 'Build artifacts: %s\n' "$build"
    exit "$status"
}

tmp_root="$(cd -- "${TMPDIR:-/tmp}" && pwd -P)"
build="$(mktemp -d "$tmp_root/arken-list-tests.XXXXXX")"
trap finish_build EXIT
cd -- "$build"

compile_command() {
    local output="$1"
    shift
    case "${compiler##*/}" in
        cl|cl.exe)
            local sources=() source
            for source in "$@"; do
                sources+=("$(cygpath -w "$source")")
            done
            MSYS_NO_PATHCONV=1 "$compiler" /nologo /std:c11 /W4 /WX /TC /D_CRT_SECURE_NO_WARNINGS \
                "${sources[@]}" "/Fe:$(cygpath -w "$output")"
            ;;
        *)
            "$compiler" -std=c11 -Wall -Wextra -Werror -pedantic "${sanitizer_flags[@]}" "$@" -o "$output"
            ;;
    esac
}

compile() {
    local log="$1.build.log"
    if compile_command "$@" "$tests_dir/test_runner.c" > "$log" 2>&1; then
        # Keep successful compiler chatter in the log, but surface warnings.
        grep -i 'warning' "$log" || true
    else
        printf '\nBUILD FAILED: %s\n' "${1##*/}" >&2
        cat "$log" >&2
        return 1
    fi
}

printf 'Building tests...\n'
ir_sources=(
    "$tests_dir/../compiler/ir/lower.c"
    "$tests_dir/../compiler/ir/verify.c"
    "$tests_dir/../compiler/ir/dump.c"
    "$tests_dir/../compiler/frontend/semantic.c"
    "$tests_dir/../compiler/frontend/resolver.c"
    "$tests_dir/../compiler/frontend/ast/ast.c"
    "$tests_dir/../compiler/frontend/parser/parser.c"
    "$tests_dir/../compiler/frontend/lexer/lexer.c"
)
compile_command "$build/arken.exe" "$tests_dir/../compiler/driver.c" "${ir_sources[@]}"
compile "$build/ir_tests.exe" "$tests_dir/test_ir.c" "${ir_sources[@]}"
compile "$build/semantic_tests.exe" \
    "$tests_dir/parser/test_semantic.c" \
    "$tests_dir/../compiler/frontend/classes.c" \
    "$tests_dir/../compiler/frontend/semantic.c" \
    "$tests_dir/../compiler/frontend/resolver.c" \
    "$tests_dir/../compiler/frontend/ast/ast.c" \
    "$tests_dir/../compiler/frontend/parser/parser.c" \
    "$tests_dir/../compiler/frontend/lexer/lexer.c"
compile "$build/resolver_tests.exe" \
    "$tests_dir/parser/test_resolver.c" \
    "$tests_dir/../compiler/frontend/resolver.c" \
    "$tests_dir/../compiler/frontend/ast/ast.c" \
    "$tests_dir/../compiler/frontend/parser/parser.c" \
    "$tests_dir/../compiler/frontend/lexer/lexer.c"
compile "$build/resolver_allocation_tests.exe" \
    "$tests_dir/parser/test_resolver_allocation.c" \
    "$tests_dir/../compiler/frontend/ast/ast.c" \
    "$tests_dir/../compiler/frontend/parser/parser.c" \
    "$tests_dir/../compiler/frontend/lexer/lexer.c"
compile "$build/parser_tests.exe" \
    "$tests_dir/parser/test_parser.c" \
    "$tests_dir/../compiler/frontend/ast/ast.c" \
    "$tests_dir/../compiler/frontend/parser/parser.c" \
    "$tests_dir/../compiler/frontend/lexer/lexer.c"
compile "$build/ast_allocation_tests.exe" \
    "$tests_dir/parser/test_ast_allocation.c" \
    "$tests_dir/../compiler/frontend/parser/parser.c" \
    "$tests_dir/../compiler/frontend/lexer/lexer.c"
compile "$build/lexer_tests.exe" \
    "$tests_dir/lexer/test_lexer.c" \
    "$tests_dir/../compiler/frontend/lexer/lexer.c"
compile "$build/linked_list_tests.exe" \
    "$tests_dir/linked_list/test_linked_list.c" \
    "$tests_dir/linked_list/list_test_adapter.c" "$production"
compile "$build/linked_list_api_tests.exe" \
    "$tests_dir/linked_list/test_linked_list_api.c" "$production"
compile "$build/validator_tests.exe" \
    "$tests_dir/validator/test_validator.c" \
    "$tests_dir/../compiler/frontend/validator/validator.c" \
    "$tests_dir/../compiler/frontend/lexer/lexer.c" "$production"
compile "$build/allocation_tests.exe" \
    "$tests_dir/validator/test_allocation.c" \
    "$tests_dir/../compiler/frontend/lexer/lexer.c"
compile "$build/delimiter_tests.exe" \
    "$tests_dir/validator/test_delimiters.c" \
    "$tests_dir/../compiler/frontend/validator/validator.c" \
    "$tests_dir/../compiler/frontend/lexer/lexer.c" "$production"

failed=()
passed=0
section() {
    printf '\n%s\n' "$1"
    printf '%s\n' '------------------------------------------------------------'
}

run_test() {
    local name="$1"
    local label="${name#*.}"
    local log="$build/$name.log"
    local indent='    '
    case "$name" in
        lexer.*)
            label="${label#*_}"
            if [[ "$name" == lexer.peek_n_ahead_* ]]; then
                label="${name#lexer.peek_n_ahead_}"
            elif [[ "$name" == lexer.skip_whitespace_* ]]; then
                label="${name#lexer.skip_whitespace_}"
            elif [[ "$name" == lexer.next_token_* ]]; then
                label="${name#lexer.next_token_}"
            fi
            indent='      '
            ;;
    esac
    label="${label//_/ }"
    case "$name" in
        validator.function_syntax) label='Function syntax (braces.ark + positive/negative cases)' ;;
        validator.delimiters) label='Delimiters (example.ark + positive/negative cases)' ;;
    esac
    shift
    if "$@" > "$log" 2>&1; then
        printf '%s[PASS] %s\n' "$indent" "$label"
        passed=$((passed + 1))
    else
        local status=$?
        printf '%s[FAIL] %s (exit %s)\n' "$indent" "$label" "$status"
        sed "s/^/${indent}       /" "$log"
        failed+=("$name")
    fi
}

run_suite() {
    local executable="$1" test_names test_case case_suffix case_function lexer_function=''
    shift
    test_names="$("$executable" --list)"
    while IFS= read -r test_case; do
        test_case="${test_case%$'\r'}"
        if [[ "$test_case" == lexer.* ]]; then
            # Lexer case names use lexer.<function suffix>_<scenario>.
            case_suffix="${test_case#lexer.}"
            case_function="lexer_${case_suffix%%_*}"
            if [[ "$case_suffix" == peek_n_ahead_* ]]; then
                case_function='lexer_peek_n_ahead'
            elif [[ "$case_suffix" == skip_whitespace_* ]]; then
                case_function='lexer_skip_whitespace'
            elif [[ "$case_suffix" == next_token_* ]]; then
                case_function='lexer_next_token'
            fi
            if [[ "$case_function" != "$lexer_function" ]]; then
                if [[ -n "$lexer_function" ]]; then
                    printf '\n'
                fi
                printf '    %s\n' "$case_function"
                lexer_function="$case_function"
            fi
        fi
        run_test "$test_case" "$executable" "$test_case" "$@"
    done <<< "$test_names"
}

section 'Driver'
for scenario in ir check shadow shadow_error resolve parse parse_errors valid missing distinct growth usage; do
    run_test "driver.$scenario" bash "$tests_dir/test-driver.sh" "$scenario"
done

section 'Linked List'
printf '  test_linked_list.c\n'
run_suite "$build/linked_list_tests.exe"
printf '\n  test_linked_list_api.c\n'
run_suite "$build/linked_list_api_tests.exe"
section 'Validator'
printf '  test_validator.c\n'
run_suite "$build/validator_tests.exe" "$tests_dir/../compiler/example_files/braces.ark"
printf '\n  test_allocation.c\n'
run_suite "$build/allocation_tests.exe"
printf '\n  test_delimiters.c\n'
run_suite "$build/delimiter_tests.exe" "$tests_dir/../compiler/example_files/example.ark"
section 'Lexer'
printf '  test_lexer.c\n'
run_suite "$build/lexer_tests.exe"
section "Resolver"
run_suite "$build/resolver_tests.exe"
section 'Semantics'
run_suite "$build/semantic_tests.exe"
section 'Intermediate representation'
run_suite "$build/ir_tests.exe"
run_suite "$build/resolver_allocation_tests.exe"
section 'Parser'
printf '  test_parser.c\n'
run_suite "$build/parser_tests.exe"
printf '\n  test_ast_allocation.c\n'
run_suite "$build/ast_allocation_tests.exe"
printf '\n============================================================\n'
printf 'Test runs: %s passed, %s failed\n' "$passed" "${#failed[@]}"
if ((${#failed[@]})); then
    printf 'Failed: %s\n' "${failed[@]}" >&2
    exit 1
fi
