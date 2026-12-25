#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
ulimit -c 0
cd "$(dirname "$0")/../.."
build=$(mktemp -d)
trap 'rm -rf -- "$build"' EXIT
export ARKEN="$build/arken"
flags=(-std=c11 -Wall -Wextra -Werror)
source tests/report.sh
section 'Backend'
printf '  Object generation\n'

reject_source() {
    echo "$1" > "$build/bad.ark" || return 1
    if bash compiler/emit-object.sh "$build/bad.ark" "$build/bad.o" 2>"$build/error"; then
        echo 'Unexpected successful compilation'
        return 1
    fi
    cat "$build/error"
    test ! -e "$build/bad.o" && grep -q "bad.ark:1:.*$2" "$build/error"
}

grep_header() { readelf -h "$obj" | grep "$1"; }
check_debug() { readelf -S "$obj" | grep '\.debug_info '; }
check_symbol() { nm -g --defined-only "$obj" | grep " T ark_fn_$1$"; }

obj="$build/native sample.o"
run_test backend.build_driver gcc "${flags[@]}" compiler/driver.c compiler/backend/c11.c compiler/ir/*.c \
    compiler/frontend/{lexer/lexer,parser/parser,ast/ast,resolver,semantic}.c -o "$ARKEN"
if (( ${#failed[@]} )); then report_totals; fi
run_test backend.emit_object bash compiler/emit-object.sh tests/target/native.ark "$obj"
if (( ${#failed[@]} == 0 )); then
    printf '  Object format and symbols\n'
    run_test backend.elf64 grep_header 'Class:.*ELF64'
    run_test backend.relocatable grep_header 'Type:.*REL'
    run_test backend.x86_64 grep_header 'Machine:.*X86-64'
    run_test backend.dwarf check_debug
    run_test backend.weighted_symbol check_symbol weighted
    run_test backend.run_symbol check_symbol run
    printf '  native.c\n'
    run_test backend.link_harness gcc "${flags[@]}" tests/target/native.c "$obj" -o "$build/test"
    if [[ -x "$build/test" ]]; then
        run_suite "$build/test"
    fi
fi
printf '  Diagnostics\n'
run_test backend.reject_float reject_source 'float64 f(){return 1.0;}' 'native backend'
run_test backend.reject_string reject_source 'string f(){return "x";}' 'native backend'
run_test backend.reject_type_mismatch reject_source 'int8 f(){return true;}' 'type mismatch'
report_totals
