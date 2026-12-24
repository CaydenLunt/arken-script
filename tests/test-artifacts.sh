#!/usr/bin/env bash
set -euo pipefail

runner="$(dirname -- "${BASH_SOURCE[0]}")/run-tests.sh"
root="$(mktemp -d "${TMPDIR:-/tmp}/arken artifacts.XXXXXX")"
trap 'rm -rf -- "$root"' EXIT
export TMPDIR="$root"
touch "$root/sentinel"
shopt -s nullglob

bash "$runner" > "$root/default.log" || { cat "$root/default.log"; exit 1; }
builds=("$root"/arken-list-tests.*)
[[ ${#builds[@]} == 0 && -f "$root/sentinel" ]]
grep '^Test runs:' "$root/default.log"

bash "$runner" --keep-artifacts > "$root/keep.log" || { cat "$root/keep.log"; exit 1; }
kept="$(sed -n 's/^Build artifacts: //p' "$root/keep.log")"
[[ -f "$kept/ast.link_argument.log" && -f "$kept/parser_tests.exe" ]]
grep '^Test runs:' "$root/keep.log"

status=0
CC=false bash "$runner" > "$root/failure.log" || status=$?
failed="$(sed -n 's/^Build artifacts: //p' "$root/failure.log")"
[[ $status == 1 && -d "$failed" && "$failed" != "$kept" && -d "$kept" ]]
printf 'Artifact cleanup and retention passed\n'
