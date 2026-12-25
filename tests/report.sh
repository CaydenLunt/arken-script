# Shared by the frontend and backend runners. Each supplies a private $build.
failed=()
passed=0
section() {
    printf '\n%s\n' "$1"
    printf '%s\n' '------------------------------------------------------------'
}

elapsed_ms() {
    local now=${EPOCHREALTIME:-$SECONDS.000000}
    printf '%d' "$(( (10#${now/[.,]/} - 10#$1) / 1000 ))"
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
    local started=${EPOCHREALTIME:-$SECONDS.000000}
    started=${started/[.,]/}
    if "$@" > "$log" 2>&1; then
        printf '%s[PASS] %s (%sms)\n' "$indent" "$label" "$(elapsed_ms "$started")"
        passed=$((passed + 1))
    else
        local status=$?
        printf '%s[FAIL] %s (exit %s, %sms)\n' "$indent" "$label" "$status" "$(elapsed_ms "$started")"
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

report_totals() {
    printf '\n============================================================\n'
    printf 'Test runs: %s passed, %s failed\n' "$passed" "${#failed[@]}"
    if ((${#failed[@]})); then
        printf 'Failed: %s\n' "${failed[@]}" >&2
        exit 1
    fi
}
