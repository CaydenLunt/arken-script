#!/usr/bin/env bash
set -Eeuo pipefail
export LC_ALL=C
cd "$(dirname "$0")/../.."
build=$(mktemp -d)
trap 'rm -rf -- "$build"' EXIT
trap 'echo "program.sh failed at line $LINENO: $BASH_COMMAND" >&2; if [[ -s $build/error ]]; then cat "$build/error" >&2; fi' ERR
export ARKEN="$build/arken"
gcc --version
gcc -dumpmachine
ld --version
uname -sm
gcc -std=c11 -Wall -Wextra -Werror compiler/driver.c compiler/backend/c11.c compiler/ir/*.c \
    compiler/frontend/{lexer/lexer,parser/parser,ast/ast,resolver,semantic}.c -o "$ARKEN"
a="$build/entry point.ark"
b="$build/lib.ark"
out="$build/test program"
link=(bash compiler/link.sh --run "$out")
echo 'Two-file call, reversed order and Linux exit status'
printf '%s' 'int32 main(){return plus(255);}// no final newline' > "$a"
echo 'int32 plus(int32 n){return n+43;}' > "$b"
for order in 0 1; do
    if ((order)); then files=("$b" "$a"); else files=("$a" "$b"); fi
    status=0
    "${link[@]}" "${files[@]}" > "$build/actual" || status=$?
    test "$status" = 42
    test ! -s "$build/actual"
done
echo 'Private output binding'
echo 'int32 main(){return show();}' > "$a"
echo 'int32 show(){return write_stdout("from lib");}' > "$b"
"${link[@]}" "$a" "$b" > "$build/actual"
printf 'from lib' > "$build/expected"
cmp "$build/expected" "$build/actual"
echo 'int32 main(){return write_stdout("");}' > "$a"
"${link[@]}" "$a" > "$build/actual"
test ! -s "$build/actual"
echo 'int32 main(){return write_stdout("Hello, World!\n");}' > "$a"
printf 'Hello, World!\n' > "$build/expected"
"${link[@]}" "$a" > "$build/actual"
cmp "$build/expected" "$build/actual"
status=0
"$out" > /dev/full || status=$?
test "$status" = 1
echo 'int32 main(){return write_stdout("a\0b\t\"\\??/\n");}' > "$a"
printf 'a\0b\t"\\??/\n' > "$build/expected"
"${link[@]}" "$a" > "$build/actual"
cmp "$build/expected" "$build/actual"

echo 'Rejected builds must preserve and never run a prior executable'
cp "$out" "$build/prior"
reject() {
    local pattern=$1
    shift
    if "${link[@]}" "$@" > "$build/actual" 2>"$build/error"; then
        echo "unexpected success for $pattern" >&2
        exit 1
    fi
    grep -E "$pattern" "$build/error"
    test ! -s "$build/actual"
    cmp "$out" "$build/prior"
}
reject 'source and output must differ' "$out"
reject 'missing int32 main' "$b"
echo 'int32 main(){return absent();}' > "$a"
reject 'entry point.ark:1:21: error: unknown name' "$b" "$a"
echo 'int32 main(){return true;}' > "$a"
reject 'entry point.ark:1:.*type mismatch' "$b" "$a"
echo 'int32 main(int32 n){return n;}' > "$a"
reject 'expected int32 main' "$a"
echo 'bool main(){return false;}' > "$a"
reject 'expected int32 main' "$a"
echo 'int32 main(){return write_stdout(1);}' > "$a"
reject 'expects one string literal' "$a"
echo 'int32 main(){return write_stdout("a","b");}' > "$a"
reject 'expects one string literal' "$a"
echo 'int32 main(){return 0;}' > "$a"
reject 'duplicate name' "$a" "$a"
echo 'int32 show(){return 1;}' > "$build/dup.ark"
reject 'duplicate name' "$a" "$b" "$build/dup.ark"
echo 'int32 broken(){' > "$b"
reject 'unexpected end of source' "$b" "$a"

# Force the real linker to fail after successful compilation.
REAL_GCC=$(command -v gcc)
export REAL_GCC
cat > "$build/gcc" <<'EOF'
#!/usr/bin/env bash
if [[ " $* " != *' -c '* && $1 == -m64 ]]; then
    exec "$REAL_GCC" "$@" -larken_missing_test_library
fi
exec "$REAL_GCC" "$@"
EOF
chmod +x "$build/gcc"
PATH="$build:$PATH" reject 'cannot find -larken_missing_test_library' "$a"
echo 'Native program checks passed'
