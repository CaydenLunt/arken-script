#!/usr/bin/env bash
# Invoked in the runner's private build directory.
set -eu

expected_status=1
case "$1" in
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
        expected='usage: arken SOURCE...'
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
