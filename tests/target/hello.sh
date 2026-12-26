#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
cd "$(dirname "$0")/../.."
build=$(mktemp -d)
trap 'rm -rf -- "$build"' EXIT
export ARKEN="$build/arken"
mkdir "$build/demo"

gcc -std=c11 -Wall -Wextra -Werror compiler/driver.c compiler/backend/c11.c \
    compiler/ir/*.c compiler/frontend/{lexer/lexer,parser/parser,ast/ast,resolver,semantic}.c \
    -o "$ARKEN"
bash compiler/link.sh "$build/demo/hello" examples/hello.ark
cp examples/hello.ark "$build/demo/"
(
    cd "$build/demo"
    readelf -h hello > elf.txt
    grep -E 'Class: +ELF64' elf.txt
    grep -E 'Machine: .*X86-64' elf.txt
    status=0
    ./hello > stdout.bin || status=$?
    printf '%s\n' "$status" | tee exit-status.txt
    test "$status" = 0
    printf 'Hello, World!\n' > ../expected
    od -An -tx1 stdout.bin
    cmp ../expected stdout.bin
    {
        gcc -dumpmachine
        gcc --version
        ld --version
        getconf GNU_LIBC_VERSION
    } > toolchain.txt
    sha256sum hello hello.ark stdout.bin exit-status.txt > SHA256SUMS
)
# Package only a verified build. Preserve executable permissions across CI download.
if [[ -n ${HELLO_ARCHIVE:-} ]]; then
    tar -czf "$HELLO_ARCHIVE" -C "$build" demo
fi
echo 'PASS: native Hello World, exact stdout and status 0'
