#!/usr/bin/env bash
# Invoked in the runner's private build directory.
set -eu

expected_status=1
case "$1" in
    json)
        exec node "$(dirname "$0")/driver-json.js"
        ;;
    ir)
        printf 'int8 f(){return 1;}' > good.ark
        printf 'int8 g(){return false;}' > bad.ark
        ./arken.exe --dump-ir good.ark >stdout.txt 2>stderr.txt
        test ! -s stderr.txt
        test "$(tr -d '\r' <stdout.txt)" = 'fn f1 f/0 int8
  v1 int8
b1
  v1 = literal 1 @0:16..17
  return v1 @0:9..18'
        expected='bad.ark:1:17: error: type mismatch'
        set -- --dump-ir bad.ark
        ;;
    check)
        printf 'int8 f(){\nreturn 127;}' > pass.ark
        printf 'int8 f(){\nreturn true;}' > mismatch.ark
        printf 'int8 f(){\n}' > missing_return.ark
        expected='mismatch.ark:2:8: error: type mismatch
missing_return.ark:2:1: error: missing return'
        set -- --check pass.ark mismatch.ark missing_return.ark
        ;;
    shadow|shadow_error|resolve)
        printf 'void f(int8 x){\n{int8 x=x;}\n}' > shadow.ark
        severity=warning
        expected_status=0
        flag=-Wshadow
        if [[ "$1" == shadow_error ]]; then
            severity=error
            expected_status=1
            flag=-Werror=shadow
        fi
        expected="shadow.ark:2:7: $severity: declaration shadows an outer name [-Wshadow]
shadow.ark:1:13: note: previous declaration"
        if [[ "$1" == resolve ]]; then
            flag=--resolve
            expected=''
        fi
        set -- "$flag" shadow.ark
        ;;
    parse)
        printf '%s' 'void f(){for(;;){break;}}' > function.ark
        expected_status=0
        expected=''
        set -- --parse function.ark
        ;;
    parse_errors)
        printf 'void f(){\nreturn }' > brace.ark
        printf 'void f() {' > eof.ark
        printf 'void f(){x++;}' > lexical.ark
        printf 'void f(){a::b;}' > colon.ark
        expected='brace.ark:2:8: error: unexpected token
eof.ark:1:11: error: unexpected end of source
lexical.ark:1:11: error: forbidden operator
colon.ark:1:11: error: unsupported character'
        set -- --parse brace.ark eof.ark lexical.ark colon.ark
        ;;
    valid)
        : > empty.ark
        printf '%s' 'return "ok"; /* comment */' > valid.ark
        expected_status=0
        expected=''
        set -- empty.ark valid.ark
        ;;
    missing)
        expected='missing.ark: error: cannot open source'
        set -- missing.ark
        ;;
    distinct)
        printf 'x\r\n\t123abc' > 'first file.ark'
        cp 'first file.ark' second.ark
        : > last.ark
        expected='first file.ark:2:2: error: malformed number
second.ark:2:2: error: malformed number'
        set -- 'first file.ark' second.ark last.ark
        ;;
    growth)
        printf '%4096s\0' '' > large.ark
        expected='large.ark:1:4097: error: invalid source byte'
        set -- large.ark
        ;;
    usage)
        expected='usage: arken [--parse|--resolve|--check|--dump-ir|--emit-c|--emit-program] [-Wshadow|-Werror=shadow] SOURCE...'
        set --
        ;;
    *) exit 2 ;;
esac

status=0
./arken.exe "$@" >stdout.txt 2>stderr.txt || status=$?
actual=$(tr -d '\r' <stderr.txt)
if [[ $status != "$expected_status" || -s stdout.txt || $actual != "$expected" ]]; then
    printf 'Expected exit %s and stderr [%s], got exit %s and stderr [%s]\n' \
        "$expected_status" "$expected" "$status" "$actual"
    cat stdout.txt
    exit 1
fi
