#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
build=$(mktemp -d)
trap 'rm -rf -- "$build"' EXIT
export ARKEN="$build/arken"
gcc -std=c11 -Wall -Wextra -Werror compiler/driver.c compiler/backend/c11.c \
    compiler/ir/*.c compiler/frontend/{lexer/lexer,parser/parser,ast/ast,resolver,semantic}.c -o "$ARKEN"
ARK_SNIPPET_DIR="$build" node --test tools/vscode/tests/language.test.js
for source in "$build"/*.ark; do
    echo "Checking $(basename "$source")"
    "$ARKEN" --check "$source"
    bash compiler/link.sh "$build/program" "$source"
    "$build/program" > "$build/actual"
    case $(basename "$source") in
        hello.ark|write_stdout.ark) printf 'Hello, World!\n' > "$build/expected" ;;
        *) : > "$build/expected" ;;
    esac
    cmp "$build/expected" "$build/actual"
done
