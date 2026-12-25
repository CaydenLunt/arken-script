#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
cc="${CC:-gcc}"
src="$(cd "$(dirname "$0")" && pwd)/probe.c"
dir="$(mktemp -d)"
trap 'rm -rf -- "$dir"' EXIT
cd "$dir"
"$cc" --version | head -n 1
"$cc" -dumpmachine
ld --version | head -n 1
getconf GNU_LIBC_VERSION
flags=(-std=c11 -Wall -Wextra -Werror -O0 -g -fno-lto)
"$cc" "${flags[@]}" -DPROBE_CALLEE -c "$src" -o callee.o
"$cc" "${flags[@]}" -c "$src" -o caller.o
"$cc" caller.o callee.o -o demo
readelf -h callee.o > header
grep 'Class:.*ELF64' header
grep 'Machine:.*X86-64' header
grep 'Type:.*REL ' header
readelf --debug-dump=decodedline callee.o | grep 'probe.c' > lines
test -s lines
nm callee.o | grep ' T probe$'
nm caller.o | grep ' U probe$'
printf 'Hello, World!\n' > expected
./demo > actual
cmp expected actual
status=0
./demo > /dev/full || status=$?
test "$status" -eq 1
printf 'PASS: cross-object call, debug lines, exact stdout, output failure\n'
