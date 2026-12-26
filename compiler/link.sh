#!/usr/bin/env bash
set -euo pipefail
run=false
if [[ ${1-} == --run ]]; then
    run=true
    shift
fi
if (( $# < 2 )); then
    echo 'usage: bash compiler/link.sh [--run] OUTPUT SOURCE...' >&2
    exit 1
fi
output=$1
shift
[[ $output == /* ]] || output=./$output
for source in "$@"; do
    if [[ $source -ef $output ]]; then
        echo 'source and output must differ' >&2
        exit 1
    fi
done
if [[ $(gcc -dumpmachine) != x86_64*-linux-* ]]; then
    echo 'expected Linux x86-64 GCC' >&2
    exit 1
fi
dir=$(mktemp -d -- "$(dirname -- "$output")/.arken.XXXXXXXX")
trap 'rm -rf -- "$dir"' EXIT
"${ARKEN:-./arken}" --emit-program -- "$@" > "$dir/program.c"
flags=(-std=c11 -m64 -g -O0 -fno-lto)
objects=()
# Shared declarations, one object per input followed by C startup.
for ((unit=0; unit <= $#; ++unit)); do
    gcc "${flags[@]}" -DARK_UNIT="$unit" -c "$dir/program.c" -o "$dir/$unit.o"
    objects+=("$dir/$unit.o")
done
gcc "${flags[@]}" -c "$(dirname -- "$0")/backend/stdout.c" -o "$dir/stdout.o"
gcc -m64 "${objects[@]}" "$dir/stdout.o" -o "$dir/program"
mv -fT -- "$dir/program" "$output"
if $run; then
    "$output"
fi
