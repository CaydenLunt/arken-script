#!/usr/bin/env bash
set -euo pipefail
if [[ $# != 2 || $2 != *.o ]]; then
    echo 'usage: bash compiler/emit-object.sh SOURCE OUTPUT.o' >&2
    exit 1
fi
if [[ $(gcc -dumpmachine) != x86_64*-linux-* ]]; then
    echo 'expected Linux x86-64 GCC' >&2
    exit 1
fi
output=$2
[[ $output == /* ]] || output=./$output
if [[ $1 -ef $output ]]; then
    echo 'source and output must differ' >&2
    exit 1
fi
dir=$(mktemp -d -- "$(dirname -- "$output")/.arken.XXXXXXXX")
trap 'rm -rf -- "$dir"' EXIT
"${ARKEN:-./arken}" --emit-c -- "$1" > "$dir/module.c"
gcc -std=c11 -m64 -g -O0 -fno-lto -c "$dir/module.c" -o "$dir/module.o"
mv -fT -- "$dir/module.o" "$output"
